/*
 * Hooda Browser — Native CSS Grid Layout Engine (W3C CSS Grid Layout Level 1)
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#include "rendering/render_grid.h"
#include "rendering/render_layer.h"
#include "rendering/render_text.h"
#include "rendering/render_canvas.h"

#include <QVector>
#include <algorithm>
#include <cmath>
#include <limits.h>

namespace khtml
{

namespace
{

static bool isGridWhitespaceText(RenderObject *obj)
{
    if (!obj || !obj->isText()) return false;
    DOM::DOMStringImpl *s = static_cast<RenderText *>(obj)->string();
    if (!s || s->l == 0) return true;
    for (unsigned i = 0; i < s->l; ++i) {
        ushort c = s->s[i].unicode();
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r' && c != '\f') return false;
    }
    return true;
}

struct GridItem {
    RenderBox *box = nullptr;
    int domIndex = 0;
    int order = 0;
    int col = 0;     // 0-based start column
    int colSpan = 1;
    int row = 0;     // 0-based start row
    int rowSpan = 1;
    bool hasExplicitCol = false;
    bool hasExplicitRow = false;
};

static int resolveTrackBasePx(const GridTrackSize &tr, int availSize)
{
    switch (tr.kind) {
    case GridTrackSize::LengthTrack:
        if (tr.length.isFixed()) return qMax(0, tr.length.value());
        if ((tr.length.isPercent() || tr.length.isCalculated()) && availSize >= 0) {
            return qMax(0, tr.length.width(availSize));
        }
        return 0;
    case GridTrackSize::MinMax:
        if (tr.minLen.isFixed()) return qMax(0, tr.minLen.value());
        if ((tr.minLen.isPercent() || tr.minLen.isCalculated()) && availSize >= 0) {
            return qMax(0, tr.minLen.width(availSize));
        }
        return 0;
    case GridTrackSize::Fr:
    case GridTrackSize::Auto:
    default:
        return 0;
    }
}

static double trackFrFactor(const GridTrackSize &tr)
{
    if (tr.kind == GridTrackSize::Fr) return qMax(0.0, tr.fr);
    if (tr.kind == GridTrackSize::MinMax && tr.maxFr > 0.0) return tr.maxFr;
    return 0.0;
}

static int resolveTrackMaxCap(const GridTrackSize &tr, int availSize)
{
    if (tr.kind == GridTrackSize::MinMax && tr.maxFr <= 0.0 && !tr.maxLen.isAuto()) {
        if (tr.maxLen.isFixed()) return qMax(0, tr.maxLen.value());
        if ((tr.maxLen.isPercent() || tr.maxLen.isCalculated()) && availSize >= 0) {
            return qMax(0, tr.maxLen.width(availSize));
        }
    }
    return INT_MAX;
}

} // anonymous namespace

RenderGrid::RenderGrid(DOM::NodeImpl *node)
    : RenderBlock(node)
{
    setChildrenInline(false);
}

RenderGrid::~RenderGrid()
{
}

void RenderGrid::addChildToFlow(RenderObject *newChild, RenderObject *beforeChild)
{
    setChildrenInline(false);

    while (beforeChild && beforeChild->parent() && beforeChild->parent() != this) {
        beforeChild = beforeChild->parent();
    }
    if (beforeChild && beforeChild->parent() != this) {
        beforeChild = nullptr;
    }

    if (newChild->isPositioned()) {
        RenderContainer::addChild(newChild, beforeChild);
        return;
    }
    if (isGridWhitespaceText(newChild) && !style()->preserveWS()) {
        RenderContainer::addChild(newChild, beforeChild);
        return;
    }
    if (newChild->isInline() && !newChild->isReplaced()) {
        RenderObject *prev = beforeChild ? beforeChild->previousSibling() : lastChild();
        if (prev && prev->isAnonymousBlock()) {
            prev->addChild(newChild);
            return;
        }
        RenderBlock *anon = createAnonymousBlock();
        RenderContainer::addChild(anon, beforeChild);
        anon->addChild(newChild);
        return;
    }

    RenderContainer::addChild(newChild, beforeChild);
}

void RenderGrid::calcMinMaxWidth()
{
    KHTMLAssert(!minMaxKnown());

    const StyleGridData *gd = style()->gridData();
    const int colGap = style()->columnGap().isFixed() ? qMax(0, style()->columnGap().value()) : 0;

    int maxChildW = 0;
    int sumChildW = 0;
    int childCount = 0;
    for (RenderObject *child = firstChild(); child; child = child->nextSibling()) {
        if (child->isPositioned() || !child->isBox()) continue;
        if (!child->minMaxKnown()) child->calcMinMaxWidth();
        int cw = child->maxWidth();
        maxChildW = qMax(maxChildW, cw);
        sumChildW += cw;
        ++childCount;
    }

    int minW = maxChildW;
    int maxW = maxChildW;
    if (gd && !gd->templateColumns.isEmpty()) {
        int fixedSum = 0;
        for (const auto &tr : gd->templateColumns) {
            fixedSum += resolveTrackBasePx(tr, 0);
        }
        int gaps = (gd->templateColumns.size() > 1) ? colGap * (gd->templateColumns.size() - 1) : 0;
        minW = qMax(minW, fixedSum + gaps);
        maxW = qMax(minW, sumChildW + gaps);
    }

    if (style()->width().isFixed() && style()->width().value() >= 0) {
        minW = maxW = calcBoxWidth(style()->width().value());
    } else {
        int bp = borderLeft() + borderRight() + paddingLeft() + paddingRight();
        minW += bp;
        maxW += bp;
    }

    if (style()->minWidth().isFixed()) {
        int mw = calcBoxWidth(style()->minWidth().value());
        minW = qMax(minW, mw);
        maxW = qMax(maxW, mw);
    }
    if (style()->maxWidth().isFixed() && !style()->maxWidth().isUndefined()) {
        int mw = calcBoxWidth(style()->maxWidth().value());
        maxW = qMin(maxW, mw);
        minW = qMin(minW, maxW);
    }

    m_minWidth = static_cast<short>(qBound(0, minW, SHRT_MAX));
    m_maxWidth = qMax(static_cast<int>(m_minWidth), maxW);
    setMinMaxKnown();
}

void RenderGrid::layout()
{
    layoutBlock(false);
}

void RenderGrid::layoutBlock(bool relayoutChildren)
{
    if (isInline() && !isReplacedBlock()) {
        setNeedsLayout(false);
        return;
    }
    KHTMLAssert(needsLayout());
    KHTMLAssert(minMaxKnown());

    if (markedForRepaint()) {
        repaintDuringLayout();
        setMarkedForRepaint(false);
    }

    if (!relayoutChildren && posChildNeedsLayout() && !normalChildNeedsLayout() && !selfNeedsLayout()) {
        layoutPositionedObjects(relayoutChildren);
        if (hasOverflowClip() && m_layer) {
            m_layer->checkScrollbarsAfterLayout();
        }
        setNeedsLayout(false);
        return;
    }

    calcWidth();
    m_overflowWidth = m_width;
    m_overflowLeft = 0;
    m_overflowTop = 0;
    m_height = 0;
    m_overflowHeight = 0;

    if (!isTableCell()) {
        initMaxMarginValues();
    }

    layoutGridItems(relayoutChildren);

    layoutPositionedObjects(relayoutChildren);

    if (hasOverflowClip() && m_layer) {
        m_layer->checkScrollbarsAfterLayout();
    }

    setNeedsLayout(false);
}

void RenderGrid::layoutGridItems(bool relayoutChildren)
{
    Q_UNUSED(relayoutChildren);

    const StyleGridData *gd = style()->gridData();
    const int padLeft = borderLeft() + paddingLeft();
    const int padRight = borderRight() + paddingRight();
    const int padTop = borderTop() + paddingTop();
    const int padBottom = borderBottom() + paddingBottom();
    const int innerWidth = qMax(0, static_cast<int>(m_width) - padLeft - padRight);

    bool hasDefiniteHeight = false;
    int definiteInnerHeight = -1;
    if (hasOverrideHeight()) {
        hasDefiniteHeight = true;
        definiteInnerHeight = qMax(0, overrideHeight() - padTop - padBottom);
    } else if (!style()->height().isAuto()) {
        int h = calcHeightUsing(style()->height());
        if (h != -1) {
            int minH = calcHeightUsing(style()->minHeight());
            int maxH = style()->maxHeight().isUndefined() ? h : calcHeightUsing(style()->maxHeight());
            if (maxH != -1) h = qMin(h, maxH);
            if (minH != -1) h = qMax(h, minH);
            hasDefiniteHeight = true;
            definiteInnerHeight = qMax(0, h - padTop - padBottom);
        }
    }

    const int colGap = qMax(0, style()->columnGap().minWidth(innerWidth));
    const int rowGap = qMax(0, style()->rowGap().minWidth(hasDefiniteHeight ? definiteInnerHeight : innerWidth));

    // 1. Collect grid items & positioned children
    QVector<GridItem> items;
    int domIdx = 0;
    for (RenderObject *child = firstChild(); child; child = child->nextSibling()) {
        if (child->isPositioned()) {
            insertPositionedObject(child);
            continue;
        }
        if (!child->isBox()) {
            child->setNeedsLayout(false);
            continue;
        }
        RenderBox *box = static_cast<RenderBox *>(child);
        box->clearOverrideSize();
        if (!box->minMaxKnown()) box->calcMinMaxWidth();

        GridItem gi;
        gi.box = box;
        gi.domIndex = domIdx++;
        gi.order = box->style()->order();
        items.append(gi);
    }

    std::stable_sort(items.begin(), items.end(), [](const GridItem &a, const GridItem &b) {
        if (a.order != b.order) return a.order < b.order;
        return a.domIndex < b.domIndex;
    });

    // 2. Build explicit column tracks (expanding auto-fill / auto-fit repeat if specified)
    QVector<GridTrackSize> colTracks = gd ? gd->templateColumns : QVector<GridTrackSize>();
    if (gd && gd->autoRepeatColumns) {
        int minTrackW = resolveTrackBasePx(gd->autoRepeatColumnTrack, innerWidth);
        if (minTrackW <= 0) minTrackW = 100;
        int count = qMax(1, (innerWidth + colGap) / qMax(1, minTrackW + colGap));
        if (gd->autoFitColumns && !items.isEmpty()) {
            count = qMin(count, items.size());
        }
        for (int c = 0; c < count; ++c) {
            colTracks.append(gd->autoRepeatColumnTrack);
        }
    }
    if (colTracks.isEmpty()) {
        GridTrackSize autoCol;
        autoCol.kind = GridTrackSize::Fr;
        autoCol.fr = 1.0;
        colTracks.append(autoCol);
    }
    const int explicitCols = colTracks.size();

    QVector<GridTrackSize> rowTracks = gd ? gd->templateRows : QVector<GridTrackSize>();
    const int explicitRows = rowTracks.size();

    // 3. Resolve explicit placements & spans for each item
    auto resolveLine = [](int line, int explicitCount) -> int {
        if (line > 0) return line - 1;
        if (line < 0) return qMax(0, explicitCount + 1 + line);
        return 0;
    };

    int numCols = explicitCols;
    int numRows = qMax(1, explicitRows);

    for (GridItem &gi : items) {
        const StyleGridData *igd = gi.box->style()->gridData();
        if (!igd) continue;

        if (igd->colStart != 0 || igd->colEnd != 0 || igd->colSpan > 0) {
            if (igd->colStart != 0 && igd->colEnd != 0) {
                int s = resolveLine(igd->colStart, explicitCols);
                int e = resolveLine(igd->colEnd, explicitCols);
                if (e <= s) e = s + 1;
                gi.col = s;
                gi.colSpan = e - s;
                gi.hasExplicitCol = true;
            } else if (igd->colStart != 0) {
                gi.col = resolveLine(igd->colStart, explicitCols);
                gi.colSpan = qMax(1, igd->colSpan);
                gi.hasExplicitCol = true;
            } else if (igd->colEnd != 0) {
                int e = resolveLine(igd->colEnd, explicitCols);
                gi.colSpan = qMax(1, igd->colSpan);
                gi.col = qMax(0, e - gi.colSpan);
                gi.hasExplicitCol = true;
            } else if (igd->colSpan > 0) {
                gi.colSpan = igd->colSpan;
            }
        }

        if (igd->rowStart != 0 || igd->rowEnd != 0 || igd->rowSpan > 0) {
            if (igd->rowStart != 0 && igd->rowEnd != 0) {
                int s = resolveLine(igd->rowStart, qMax(1, explicitRows));
                int e = resolveLine(igd->rowEnd, qMax(1, explicitRows));
                if (e <= s) e = s + 1;
                gi.row = s;
                gi.rowSpan = e - s;
                gi.hasExplicitRow = true;
            } else if (igd->rowStart != 0) {
                gi.row = resolveLine(igd->rowStart, qMax(1, explicitRows));
                gi.rowSpan = qMax(1, igd->rowSpan);
                gi.hasExplicitRow = true;
            } else if (igd->rowEnd != 0) {
                int e = resolveLine(igd->rowEnd, qMax(1, explicitRows));
                gi.rowSpan = qMax(1, igd->rowSpan);
                gi.row = qMax(0, e - gi.rowSpan);
                gi.hasExplicitRow = true;
            } else if (igd->rowSpan > 0) {
                gi.rowSpan = igd->rowSpan;
            }
        }

        if (gi.hasExplicitCol) numCols = qMax(numCols, gi.col + gi.colSpan);
        if (gi.hasExplicitRow) numRows = qMax(numRows, gi.row + gi.rowSpan);
        gi.colSpan = qMin(gi.colSpan, qMax(numCols, gi.colSpan));
    }

    // 4. Auto-place items into occupancy matrix
    const bool colFlow = gd && (gd->autoFlow == GAF_COLUMN || gd->autoFlow == GAF_COLUMN_DENSE);
    const bool denseFlow = gd && (gd->autoFlow == GAF_ROW_DENSE || gd->autoFlow == GAF_COLUMN_DENSE);

    QVector<QVector<bool>> occupied;
    auto ensureGridSize = [&](int rCount, int cCount) {
        if (cCount > numCols) numCols = cCount;
        if (rCount > numRows) numRows = rCount;
        if (occupied.size() < numRows) occupied.resize(numRows);
        for (int r = 0; r < numRows; ++r) {
            if (occupied[r].size() < numCols) occupied[r].resize(numCols, false);
        }
    };
    auto canPlace = [&](int r, int c, int rSpan, int cSpan) -> bool {
        if (!colFlow && c + cSpan > numCols) return false;
        if (colFlow && r + rSpan > numRows) return false;
        ensureGridSize(r + rSpan, c + cSpan);
        for (int dr = 0; dr < rSpan; ++dr) {
            for (int dc = 0; dc < cSpan; ++dc) {
                if (occupied[r + dr][c + dc]) return false;
            }
        }
        return true;
    };
    auto markOccupied = [&](int r, int c, int rSpan, int cSpan) {
        ensureGridSize(r + rSpan, c + cSpan);
        for (int dr = 0; dr < rSpan; ++dr) {
            for (int dc = 0; dc < cSpan; ++dc) {
                occupied[r + dr][c + dc] = true;
            }
        }
    };

    ensureGridSize(numRows, numCols);

    // Place items with both explicit row and col first
    for (GridItem &gi : items) {
        if (gi.hasExplicitCol && gi.hasExplicitRow) {
            markOccupied(gi.row, gi.col, gi.rowSpan, gi.colSpan);
        }
    }

    // Place items with only one explicit axis or fully auto
    int cursorR = 0, cursorC = 0;
    for (GridItem &gi : items) {
        if (gi.hasExplicitCol && gi.hasExplicitRow) continue;

        if (gi.hasExplicitRow && !gi.hasExplicitCol) {
            int c = 0;
            while (!canPlace(gi.row, c, gi.rowSpan, gi.colSpan)) {
                ++c;
                if (c + gi.colSpan > numCols) {
                    ensureGridSize(gi.row + gi.rowSpan, c + gi.colSpan);
                }
            }
            gi.col = c;
            markOccupied(gi.row, gi.col, gi.rowSpan, gi.colSpan);
        } else if (gi.hasExplicitCol && !gi.hasExplicitRow) {
            int r = 0;
            while (!canPlace(r, gi.col, gi.rowSpan, gi.colSpan)) {
                ++r;
            }
            gi.row = r;
            markOccupied(gi.row, gi.col, gi.rowSpan, gi.colSpan);
        } else if (!colFlow) {
            int r = denseFlow ? 0 : cursorR;
            int c = denseFlow ? 0 : cursorC;
            while (true) {
                if (c + gi.colSpan > numCols) {
                    c = 0;
                    ++r;
                }
                if (canPlace(r, c, gi.rowSpan, gi.colSpan)) {
                    gi.row = r;
                    gi.col = c;
                    markOccupied(r, c, gi.rowSpan, gi.colSpan);
                    cursorR = r;
                    cursorC = c + gi.colSpan;
                    break;
                }
                ++c;
            }
        } else {
            int r = denseFlow ? 0 : cursorR;
            int c = denseFlow ? 0 : cursorC;
            while (true) {
                if (r + gi.rowSpan > numRows) {
                    r = 0;
                    ++c;
                    ensureGridSize(numRows, c + gi.colSpan);
                }
                if (canPlace(r, c, gi.rowSpan, gi.colSpan)) {
                    gi.row = r;
                    gi.col = c;
                    markOccupied(r, c, gi.rowSpan, gi.colSpan);
                    cursorR = r + gi.rowSpan;
                    cursorC = c;
                    break;
                }
                ++r;
            }
        }
    }

    // Grow implicit track definitions
    GridTrackSize autoColDef = gd ? gd->autoColumns : GridTrackSize();
    GridTrackSize autoRowDef = gd ? gd->autoRows : GridTrackSize();
    while (colTracks.size() < numCols) colTracks.append(autoColDef);
    while (rowTracks.size() < numRows) rowTracks.append(autoRowDef);

    // 5. Resolve Column Track Widths
    QVector<int> colSizes(numCols, 0);
    double totalColFr = 0.0;
    int totalColGaps = (numCols > 1) ? colGap * (numCols - 1) : 0;

    for (int c = 0; c < numCols; ++c) {
        colSizes[c] = resolveTrackBasePx(colTracks[c], innerWidth);
        totalColFr += trackFrFactor(colTracks[c]);
    }

    // Measure intrinsic width for `auto` column tracks from single-column items
    for (const GridItem &gi : items) {
        if (gi.colSpan == 1 && colTracks[gi.col].kind == GridTrackSize::Auto) {
            RenderStyle *cs = gi.box->style();
            int ml = cs->marginLeft().isAuto() ? 0 : cs->marginLeft().minWidth(innerWidth);
            int mr = cs->marginRight().isAuto() ? 0 : cs->marginRight().minWidth(innerWidth);
            int itemW = gi.box->maxWidth() + ml + mr;
            if (cs->width().isFixed()) {
                itemW = gi.box->calcBoxWidth(cs->width().value()) + ml + mr;
            }
            colSizes[gi.col] = qMax(colSizes[gi.col], itemW);
        }
    }

    // Distribute remaining width to `fr` columns (respecting minmax floors)
    if (totalColFr > 0.0) {
        int fixedUsed = totalColGaps;
        for (int c = 0; c < numCols; ++c) {
            if (trackFrFactor(colTracks[c]) <= 0.0) {
                fixedUsed += colSizes[c];
            }
        }
        int freeForFr = qMax(0, innerWidth - fixedUsed);
        // Iterative floor clamp for minmax(min, Xfr)
        QVector<bool> colFrozen(numCols, false);
        for (int iter = 0; iter < numCols + 1; ++iter) {
            double activeFr = 0.0;
            int frozenFrUsed = 0;
            for (int c = 0; c < numCols; ++c) {
                double f = trackFrFactor(colTracks[c]);
                if (f > 0.0) {
                    if (colFrozen[c]) frozenFrUsed += colSizes[c];
                    else activeFr += f;
                }
            }
            if (activeFr <= 0.0) break;
            double unitPx = static_cast<double>(qMax(0, freeForFr - frozenFrUsed)) / activeFr;
            bool clampedAny = false;
            for (int c = 0; c < numCols; ++c) {
                double f = trackFrFactor(colTracks[c]);
                if (f > 0.0 && !colFrozen[c]) {
                    int minFloor = resolveTrackBasePx(colTracks[c], innerWidth);
                    int proposed = static_cast<int>(std::lround(unitPx * f));
                    if (proposed < minFloor) {
                        colSizes[c] = minFloor;
                        colFrozen[c] = true;
                        clampedAny = true;
                    } else {
                        colSizes[c] = proposed;
                    }
                }
            }
            if (!clampedAny) break;
        }
    }

    // 6. First layout pass at cell widths to measure intrinsic heights for `auto` rows
    QVector<int> rowSizes(numRows, 0);
    double totalRowFr = 0.0;
    int totalRowGaps = (numRows > 1) ? rowGap * (numRows - 1) : 0;

    for (int r = 0; r < numRows; ++r) {
        rowSizes[r] = resolveTrackBasePx(rowTracks[r], hasDefiniteHeight ? definiteInnerHeight : -1);
        totalRowFr += trackFrFactor(rowTracks[r]);
    }

    const EAlignItems containerJustifyItems = gd ? gd->justifyItems : AI_STRETCH;
    const EAlignItems containerAlignItems = style()->alignItems();

    auto cellSpanSize = [](const QVector<int> &sizes, int start, int span, int gap) -> int {
        int sum = 0;
        for (int k = 0; k < span && start + k < sizes.size(); ++k) {
            if (k > 0) sum += gap;
            sum += sizes[start + k];
        }
        return sum;
    };

    for (const GridItem &gi : items) {
        RenderBox *box = gi.box;
        RenderStyle *cs = box->style();
        int cellW = cellSpanSize(colSizes, gi.col, gi.colSpan, colGap);
        int ml = cs->marginLeft().isAuto() ? 0 : cs->marginLeft().minWidth(cellW);
        int mr = cs->marginRight().isAuto() ? 0 : cs->marginRight().minWidth(cellW);
        int mt = cs->marginTop().isAuto() ? 0 : cs->marginTop().minWidth(innerWidth);
        int mb = cs->marginBottom().isAuto() ? 0 : cs->marginBottom().minWidth(innerWidth);

        EAlignItems jSelf = (cs->gridData() && cs->gridData()->justifySelf != AI_AUTO)
                                ? cs->gridData()->justifySelf
                                : containerJustifyItems;
        int itemW = qMax(0, cellW - ml - mr);
        if (!cs->width().isAuto()) {
            itemW = qMax(0, box->calcBoxWidth(cs->width().width(cellW)));
        } else if (jSelf != AI_STRETCH) {
            itemW = qMin(itemW, qMax(0, box->maxWidth()));
        }

        box->setOverrideWidth(itemW);
        box->clearOverrideHeight();
        box->setNeedsLayout(true, false);
        box->layout();

        int neededH = box->height() + mt + mb;
        if (gi.rowSpan == 1 && (rowTracks[gi.row].kind == GridTrackSize::Auto || rowTracks[gi.row].kind == GridTrackSize::MinMax)) {
            int maxCap = resolveTrackMaxCap(rowTracks[gi.row], hasDefiniteHeight ? definiteInnerHeight : -1);
            rowSizes[gi.row] = qMax(rowSizes[gi.row], qMin(neededH, maxCap));
        } else if (gi.rowSpan > 1) {
            int curSpanH = cellSpanSize(rowSizes, gi.row, gi.rowSpan, rowGap);
            if (neededH > curSpanH) {
                int extra = neededH - curSpanH;
                rowSizes[gi.row + gi.rowSpan - 1] += extra;
            }
        }
    }

    // Distribute remaining definite height to `fr` rows
    if (totalRowFr > 0.0 && hasDefiniteHeight) {
        int fixedUsed = totalRowGaps;
        for (int r = 0; r < numRows; ++r) {
            if (trackFrFactor(rowTracks[r]) <= 0.0) {
                fixedUsed += rowSizes[r];
            }
        }
        int freeForFr = qMax(0, definiteInnerHeight - fixedUsed);
        double unitPx = static_cast<double>(freeForFr) / totalRowFr;
        for (int r = 0; r < numRows; ++r) {
            double f = trackFrFactor(rowTracks[r]);
            if (f > 0.0) {
                int minFloor = resolveTrackBasePx(rowTracks[r], definiteInnerHeight);
                rowSizes[r] = qMax(minFloor, static_cast<int>(std::lround(unitPx * f)));
            }
        }
    }

    // 7. Compute track start positions (honoring justify-content & align-content)
    int totalColsW = totalColGaps;
    for (int w : colSizes) totalColsW += w;
    int freeX = qMax(0, innerWidth - totalColsW);
    double colOffset = 0.0, colExtraGap = 0.0;
    switch (style()->justifyContent()) {
    case JC_FLEX_END:      colOffset = freeX; break;
    case JC_CENTER:        colOffset = freeX * 0.5; break;
    case JC_SPACE_BETWEEN: if (numCols > 1) colExtraGap = static_cast<double>(freeX) / (numCols - 1); break;
    case JC_SPACE_AROUND:  if (numCols > 0) { colExtraGap = static_cast<double>(freeX) / numCols; colOffset = colExtraGap * 0.5; } break;
    case JC_SPACE_EVENLY:  if (numCols > 0) { colExtraGap = static_cast<double>(freeX) / (numCols + 1); colOffset = colExtraGap; } break;
    case JC_FLEX_START:
    default:               break;
    }

    QVector<int> colPos(numCols, 0);
    double cx = colOffset;
    for (int c = 0; c < numCols; ++c) {
        colPos[c] = static_cast<int>(std::lround(cx));
        cx += colSizes[c] + colGap + colExtraGap;
    }

    int totalRowsH = totalRowGaps;
    for (int h : rowSizes) totalRowsH += h;
    int freeY = hasDefiniteHeight ? qMax(0, definiteInnerHeight - totalRowsH) : 0;
    double rowOffset = 0.0, rowExtraGap = 0.0;
    switch (style()->alignContent()) {
    case AC_FLEX_END:      rowOffset = freeY; break;
    case AC_CENTER:        rowOffset = freeY * 0.5; break;
    case AC_SPACE_BETWEEN: if (numRows > 1) rowExtraGap = static_cast<double>(freeY) / (numRows - 1); break;
    case AC_SPACE_AROUND:  if (numRows > 0) { rowExtraGap = static_cast<double>(freeY) / numRows; rowOffset = rowExtraGap * 0.5; } break;
    case AC_SPACE_EVENLY:  if (numRows > 0) { rowExtraGap = static_cast<double>(freeY) / (numRows + 1); rowOffset = rowExtraGap; } break;
    case AC_FLEX_START:
    case AC_STRETCH:
    default:               break;
    }

    QVector<int> rowPos(numRows, 0);
    double cy = rowOffset;
    for (int r = 0; r < numRows; ++r) {
        rowPos[r] = static_cast<int>(std::lround(cy));
        cy += rowSizes[r] + rowGap + rowExtraGap;
    }

    // 8. Final layout pass & positioning for each item inside its cell
    for (const GridItem &gi : items) {
        RenderBox *box = gi.box;
        RenderStyle *cs = box->style();

        int cellX = colPos[gi.col];
        int cellY = rowPos[gi.row];
        int cellW = (colPos[gi.col + gi.colSpan - 1] + colSizes[gi.col + gi.colSpan - 1]) - cellX;
        int cellH = (rowPos[gi.row + gi.rowSpan - 1] + rowSizes[gi.row + gi.rowSpan - 1]) - cellY;

        int ml = cs->marginLeft().isAuto() ? 0 : cs->marginLeft().minWidth(cellW);
        int mr = cs->marginRight().isAuto() ? 0 : cs->marginRight().minWidth(cellW);
        int mt = cs->marginTop().isAuto() ? 0 : cs->marginTop().minWidth(innerWidth);
        int mb = cs->marginBottom().isAuto() ? 0 : cs->marginBottom().minWidth(innerWidth);

        EAlignItems jSelf = (cs->gridData() && cs->gridData()->justifySelf != AI_AUTO)
                                ? cs->gridData()->justifySelf
                                : containerJustifyItems;
        EAlignItems aSelf = (cs->alignSelf() != AI_AUTO) ? cs->alignSelf() : containerAlignItems;

        int targetW = qMax(0, cellW - ml - mr);
        if (!cs->width().isAuto()) {
            targetW = qMax(0, box->calcBoxWidth(cs->width().width(cellW)));
        } else if (jSelf != AI_STRETCH) {
            targetW = qMin(targetW, qMax(0, box->maxWidth()));
        }

        bool stretchH = (aSelf == AI_STRETCH && cs->height().isAuto() &&
                         !cs->marginTop().isAuto() && !cs->marginBottom().isAuto());
        int targetH = -1;
        if (!cs->height().isAuto()) {
            targetH = qMax(0, box->calcBoxHeight(cs->height().width(cellH)));
        } else if (stretchH) {
            targetH = qMax(0, cellH - mt - mb);
        }

        box->setMarginLeft(static_cast<short>(ml));
        box->setMarginRight(static_cast<short>(mr));
        box->setMarginTop(static_cast<short>(mt));
        box->setMarginBottom(static_cast<short>(mb));
        box->setOverrideWidth(targetW);
        if (targetH >= 0) {
            box->setOverrideHeight(targetH);
        } else {
            box->clearOverrideHeight();
        }
        box->setNeedsLayout(true, false);
        box->layout();

        int finalW = box->width();
        int finalH = box->height();

        int offX = ml;
        int freeItemX = cellW - finalW - ml - mr;
        if (cs->marginLeft().isAuto() && cs->marginRight().isAuto()) {
            offX = qMax(0, freeItemX) / 2;
        } else if (cs->marginLeft().isAuto()) {
            offX = qMax(0, freeItemX);
        } else if (!cs->marginRight().isAuto()) {
            if (jSelf == AI_CENTER) offX = ml + freeItemX / 2;
            else if (jSelf == AI_FLEX_END) offX = cellW - finalW - mr;
        }

        int offY = mt;
        int freeItemY = cellH - finalH - mt - mb;
        if (cs->marginTop().isAuto() && cs->marginBottom().isAuto()) {
            offY = qMax(0, freeItemY) / 2;
        } else if (cs->marginTop().isAuto()) {
            offY = qMax(0, freeItemY);
        } else if (!cs->marginBottom().isAuto()) {
            if (aSelf == AI_CENTER) offY = mt + freeItemY / 2;
            else if (aSelf == AI_FLEX_END) offY = cellH - finalH - mb;
        }

        int x = padLeft + cellX + offX;
        int y = padTop + cellY + offY;
        box->setPos(x, y);

        m_overflowWidth = qMax(m_overflowWidth, x + box->rightmostPosition(true, true));
        m_overflowHeight = qMax(m_overflowHeight, y + box->lowestPosition(true, true));
        m_overflowLeft = qMin(m_overflowLeft, x + box->leftmostPosition(true, true));
        m_overflowTop = qMin(m_overflowTop, y + box->highestPosition(true, true));
    }

    // 9. Finalize container height
    if (hasDefiniteHeight) {
        m_height = definiteInnerHeight + padTop + padBottom;
    } else {
        m_height = totalRowsH + padTop + padBottom;
        int minH = calcHeightUsing(style()->minHeight());
        int maxH = style()->maxHeight().isUndefined() ? m_height : calcHeightUsing(style()->maxHeight());
        if (maxH != -1) m_height = qMin(m_height, maxH);
        if (minH != -1) m_height = qMax(m_height, minH);
    }
    m_overflowWidth = qMax(m_overflowWidth, static_cast<int>(m_width));
    m_overflowHeight = qMax(m_overflowHeight, m_height);
}

} // namespace khtml
