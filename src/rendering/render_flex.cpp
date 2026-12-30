/*
 * Neo Nexus — CSS Flexible Box Layout Engine (W3C CSS Flexbox Level 1)
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#include "rendering/render_flex.h"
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

static bool isWhitespaceOnlyText(RenderObject *obj)
{
    if (!obj || !obj->isText()) {
        return false;
    }
    RenderText *rt = static_cast<RenderText *>(obj);
    DOM::DOMStringImpl *s = rt->string();
    if (!s || s->l == 0) {
        return true;
    }
    for (unsigned i = 0; i < s->l; ++i) {
        ushort c = s->s[i].unicode();
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r' && c != '\f') {
            return false;
        }
    }
    return true;
}

static int resolveBorderBoxLength(RenderBox *item, const Length &len, int refSize, bool isWidth)
{
    int raw = len.width(refSize);
    int res = isWidth ? item->calcBoxWidth(raw) : item->calcBoxHeight(raw);
    return qMax(0, res);
}

static bool isLengthDefinite(const Length &len, int refSize)
{
    if (len.isFixed()) {
        return true;
    }
    if ((len.isPercent() || len.isCalculated()) && refSize >= 0) {
        return true;
    }
    return false;
}

struct FlexItem {
    RenderBox *box = nullptr;
    int domIndex = 0;
    int order = 0;

    float flexGrow = 0.0f;
    float flexShrink = 1.0f;

    int marginLeft = 0;
    int marginRight = 0;
    int marginTop = 0;
    int marginBottom = 0;
    bool autoMarginLeft = false;
    bool autoMarginRight = false;
    bool autoMarginTop = false;
    bool autoMarginBottom = false;

    int mainStartMargin = 0;
    int mainEndMargin = 0;
    int crossStartMargin = 0;
    int crossEndMargin = 0;
    bool autoMainStart = false;
    bool autoMainEnd = false;
    bool autoCrossStart = false;
    bool autoCrossEnd = false;

    double baseSize = 0.0;
    double hypotheticalMain = 0.0;
    double minMain = 0.0;
    double maxMain = 1e9;
    double targetMain = 0.0;
    int resolvedMain = 0;
    bool frozen = false;

    int crossSize = 0;
    int baseline = 0;
    EAlignItems alignSelf = AI_AUTO;
};

struct FlexLine {
    QVector<int> itemIndices;
    int crossSize = 0;
    int maxAscent = 0;
    int mainExtent = 0;
};

} // anonymous namespace

RenderFlex::RenderFlex(DOM::NodeImpl *node)
    : RenderBlock(node)
{
    setChildrenInline(false);
}

RenderFlex::~RenderFlex()
{
}

void RenderFlex::addChildToFlow(RenderObject *newChild, RenderObject *beforeChild)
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

    // Per CSS Flexbox §4, whitespace-only text nodes directly inside a flex container
    // do not generate anonymous flex items.
    if (isWhitespaceOnlyText(newChild) && !style()->preserveWS()) {
        RenderContainer::addChild(newChild, beforeChild);
        return;
    }

    // Non-whitespace inline runs are wrapped in anonymous block flex items.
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

void RenderFlex::calcMinMaxWidth()
{
    KHTMLAssert(!minMaxKnown());

    const bool isRow = (style()->flexDirection() == FLEX_ROW || style()->flexDirection() == FLEX_ROW_REVERSE);
    const bool isWrap = (style()->flexWrap() != FLEX_NOWRAP);
    const int colGap = style()->columnGap().isFixed() ? qMax(0, style()->columnGap().value()) : 0;

    int minW = 0;
    int maxW = 0;
    int itemCount = 0;

    for (RenderObject *child = firstChild(); child; child = child->nextSibling()) {
        if (child->isPositioned() || !child->isBox()) {
            continue;
        }
        if (!child->minMaxKnown()) {
            child->calcMinMaxWidth();
        }
        RenderStyle *cs = child->style();
        int ml = cs->marginLeft().isFixed() ? cs->marginLeft().value() : 0;
        int mr = cs->marginRight().isFixed() ? cs->marginRight().value() : 0;
        int childMin = child->minWidth() + ml + mr;
        int childMax = child->maxWidth() + ml + mr;

        if (isRow) {
            if (isWrap) {
                minW = qMax(minW, childMin);
            } else {
                if (itemCount > 0) {
                    minW += colGap;
                }
                minW += childMin;
            }
            if (itemCount > 0) {
                maxW += colGap;
            }
            maxW += childMax;
        } else {
            minW = qMax(minW, childMin);
            maxW = qMax(maxW, childMax);
        }
        ++itemCount;
    }

    // Apply container's own CSS width if fixed
    if (style()->width().isFixed() && style()->width().value() >= 0) {
        int fw = calcBoxWidth(style()->width().value());
        minW = maxW = fw;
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

void RenderFlex::layout()
{
    layoutBlock(false);
}

void RenderFlex::layoutBlock(bool relayoutChildren)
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

    if (scrollsOverflow() && m_layer) {
        if (style()->overflowX() == OSCROLL) {
            m_layer->showScrollbar(Qt::Horizontal, true);
        }
        if (style()->overflowY() == OSCROLL) {
            m_layer->showScrollbar(Qt::Vertical, true);
        }
    }

    layoutFlexItems(relayoutChildren);

    layoutPositionedObjects(relayoutChildren);

    if (hasOverflowClip() && m_layer) {
        m_layer->checkScrollbarsAfterLayout();
    }

    setNeedsLayout(false);
}

void RenderFlex::layoutFlexItems(bool relayoutChildren)
{
    Q_UNUSED(relayoutChildren);

    const EFlexDirection dir = style()->flexDirection();
    const bool isRow = (dir == FLEX_ROW || dir == FLEX_ROW_REVERSE);
    const bool isMainReverse = (dir == FLEX_ROW_REVERSE || dir == FLEX_COLUMN_REVERSE);
    const bool isWrap = (style()->flexWrap() != FLEX_NOWRAP);
    const bool isWrapReverse = (style()->flexWrap() == FLEX_WRAP_REVERSE);

    const int padLeft = borderLeft() + paddingLeft();
    const int padRight = borderRight() + paddingRight();
    const int padTop = borderTop() + paddingTop();
    const int padBottom = borderBottom() + paddingBottom();

    const int innerWidth = qMax(0, static_cast<int>(m_width) - padLeft - padRight);

    // Determine definite container inner height if specified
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
            if (maxH != -1) {
                h = qMin(h, maxH);
            }
            if (minH != -1) {
                h = qMax(h, minH);
            }
            hasDefiniteHeight = true;
            definiteInnerHeight = qMax(0, h - padTop - padBottom);
        }
    }

    const int colGap = qMax(0, style()->columnGap().minWidth(innerWidth));
    const int rowGap = qMax(0, style()->rowGap().minWidth(hasDefiniteHeight ? definiteInnerHeight : innerWidth));
    const int mainGap = isRow ? colGap : rowGap;
    const int crossGap = isRow ? rowGap : colGap;

    const int availMain = isRow ? innerWidth : (hasDefiniteHeight ? definiteInnerHeight : -1);
    const int availCross = isRow ? (hasDefiniteHeight ? definiteInnerHeight : -1) : innerWidth;

    // 1. Collect flex items and register positioned children
    QVector<FlexItem> items;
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
        RenderStyle *cs = box->style();

        FlexItem fi;
        fi.box = box;
        fi.domIndex = domIdx++;
        fi.order = cs->order();
        fi.flexGrow = cs->flexGrow();
        fi.flexShrink = cs->flexShrink();
        fi.alignSelf = cs->alignSelf();

        // Margins (per CSS spec, percentage margins resolve against container inline/width size)
        fi.autoMarginLeft = cs->marginLeft().isAuto();
        fi.autoMarginRight = cs->marginRight().isAuto();
        fi.autoMarginTop = cs->marginTop().isAuto();
        fi.autoMarginBottom = cs->marginBottom().isAuto();

        fi.marginLeft = fi.autoMarginLeft ? 0 : cs->marginLeft().minWidth(innerWidth);
        fi.marginRight = fi.autoMarginRight ? 0 : cs->marginRight().minWidth(innerWidth);
        fi.marginTop = fi.autoMarginTop ? 0 : cs->marginTop().minWidth(innerWidth);
        fi.marginBottom = fi.autoMarginBottom ? 0 : cs->marginBottom().minWidth(innerWidth);

        if (isRow) {
            fi.mainStartMargin = fi.marginLeft;
            fi.mainEndMargin = fi.marginRight;
            fi.crossStartMargin = fi.marginTop;
            fi.crossEndMargin = fi.marginBottom;
            fi.autoMainStart = fi.autoMarginLeft;
            fi.autoMainEnd = fi.autoMarginRight;
            fi.autoCrossStart = fi.autoMarginTop;
            fi.autoCrossEnd = fi.autoMarginBottom;
        } else {
            fi.mainStartMargin = fi.marginTop;
            fi.mainEndMargin = fi.marginBottom;
            fi.crossStartMargin = fi.marginLeft;
            fi.crossEndMargin = fi.marginRight;
            fi.autoMainStart = fi.autoMarginTop;
            fi.autoMainEnd = fi.autoMarginBottom;
            fi.autoCrossStart = fi.autoMarginLeft;
            fi.autoCrossEnd = fi.autoMarginRight;
        }

        items.append(fi);
    }

    // Stable sort by CSS `order`
    std::stable_sort(items.begin(), items.end(), [](const FlexItem &a, const FlexItem &b) {
        if (a.order != b.order) {
            return a.order < b.order;
        }
        return a.domIndex < b.domIndex;
    });

    // 2. Compute Flex Base Size & Hypothetical Main Size (W3C Flexbox §9.2)
    for (int i = 0; i < items.size(); ++i) {
        FlexItem &fi = items[i];
        RenderBox *box = fi.box;
        RenderStyle *cs = box->style();

        box->clearOverrideSize();
        if (!box->minMaxKnown()) {
            box->calcMinMaxWidth();
        }

        // Resolve min/max main-axis constraints (W3C Flexbox §4.5 automatic minimum size)
        const Length &minMainLen = isRow ? cs->minWidth() : cs->minHeight();
        const Length &maxMainLen = isRow ? cs->maxWidth() : cs->maxHeight();
        if (!minMainLen.isAuto() && isLengthDefinite(minMainLen, availMain)) {
            fi.minMain = resolveBorderBoxLength(box, minMainLen, qMax(0, availMain), isRow);
        } else {
            fi.minMain = 0.0;
        }
        if (isRow && fi.minMain == 0.0 && cs->overflowX() == OVISIBLE &&
            cs->width().isAuto() && cs->flexBasis().isAuto() && box->minWidth() > 0) {
            fi.minMain = static_cast<double>(box->minWidth());
        }
        if (!maxMainLen.isAuto() && !maxMainLen.isUndefined() && isLengthDefinite(maxMainLen, availMain)) {
            fi.maxMain = resolveBorderBoxLength(box, maxMainLen, qMax(0, availMain), isRow);
        } else {
            fi.maxMain = 1e9;
        }
        if (fi.maxMain < fi.minMain) {
            fi.maxMain = fi.minMain;
        }

        // Determine flex base size
        Length basis = cs->flexBasis();
        if (basis.isAuto()) {
            basis = isRow ? cs->width() : cs->height();
        }

        if (!basis.isAuto() && isLengthDefinite(basis, availMain)) {
            fi.baseSize = resolveBorderBoxLength(box, basis, qMax(0, availMain), isRow);
        } else if (isRow) {
            if (box->isReplaced() && !box->isInlineBlockOrInlineTable()) {
                fi.baseSize = box->calcReplacedWidth() + box->borderLeft() + box->borderRight() +
                              box->paddingLeft() + box->paddingRight();
            } else {
                fi.baseSize = static_cast<double>(qMax(0, box->maxWidth()));
            }
        } else {
            // Column intrinsic height: measure item at its cross width
            EAlignItems effAlign = (fi.alignSelf != AI_AUTO) ? fi.alignSelf : style()->alignItems();
            int measureW = -1;
            if (!cs->width().isAuto() && isLengthDefinite(cs->width(), innerWidth)) {
                measureW = resolveBorderBoxLength(box, cs->width(), innerWidth, true);
            } else if (effAlign == AI_STRETCH && !fi.autoCrossStart && !fi.autoCrossEnd) {
                measureW = qMax(0, innerWidth - fi.marginLeft - fi.marginRight);
            } else {
                measureW = qMin(qMax(0, box->maxWidth()), qMax(0, innerWidth - fi.marginLeft - fi.marginRight));
            }
            box->setOverrideWidth(measureW);
            box->clearOverrideHeight();
            box->setNeedsLayout(true, false);
            box->layout();
            fi.baseSize = static_cast<double>(qMax(0, box->height()));
            box->clearOverrideSize();
        }

        fi.hypotheticalMain = qBound(fi.minMain, fi.baseSize, fi.maxMain);
    }

    // 3. Collect Flex Items into Flex Lines (W3C Flexbox §9.3)
    QVector<FlexLine> lines;
    if (!items.isEmpty()) {
        if (!isWrap || availMain < 0) {
            FlexLine line;
            for (int i = 0; i < items.size(); ++i) {
                line.itemIndices.append(i);
            }
            lines.append(line);
        } else {
            FlexLine cur;
            double curSum = 0.0;
            for (int i = 0; i < items.size(); ++i) {
                const FlexItem &fi = items[i];
                double outerMain = fi.hypotheticalMain + fi.mainStartMargin + fi.mainEndMargin;
                if (!cur.itemIndices.isEmpty() && curSum + mainGap + outerMain > availMain + 0.5) {
                    lines.append(cur);
                    cur = FlexLine();
                    curSum = 0.0;
                }
                if (!cur.itemIndices.isEmpty()) {
                    curSum += mainGap;
                }
                cur.itemIndices.append(i);
                curSum += outerMain;
            }
            if (!cur.itemIndices.isEmpty()) {
                lines.append(cur);
            }
        }
    }

    // 4. Resolve Flexible Lengths per Line (W3C Flexbox §9.7)
    for (int li = 0; li < lines.size(); ++li) {
        FlexLine &line = lines[li];
        const int count = line.itemIndices.size();
        const double totalGaps = (count > 1) ? static_cast<double>(mainGap) * (count - 1) : 0.0;

        double sumHypOuter = totalGaps;
        for (int idx : line.itemIndices) {
            const FlexItem &fi = items[idx];
            sumHypOuter += fi.hypotheticalMain + fi.mainStartMargin + fi.mainEndMargin;
        }

        const double lineTargetMain = (availMain >= 0) ? static_cast<double>(availMain) : sumHypOuter;
        const bool growing = (lineTargetMain >= sumHypOuter);

        for (int idx : line.itemIndices) {
            FlexItem &fi = items[idx];
            fi.targetMain = fi.baseSize;
            fi.frozen = false;
            if ((growing && fi.flexGrow <= 0.0f) || (!growing && fi.flexShrink <= 0.0f)) {
                fi.targetMain = fi.hypotheticalMain;
                fi.frozen = true;
            }
        }

        // Initial free space
        double initialFreeSpace = lineTargetMain - totalGaps;
        for (int idx : line.itemIndices) {
            const FlexItem &fi = items[idx];
            initialFreeSpace -= (fi.frozen ? fi.targetMain : fi.baseSize) + fi.mainStartMargin + fi.mainEndMargin;
        }

        for (int iter = 0; iter < count + 2; ++iter) {
            double sumFlexFactors = 0.0;
            double sumScaledShrink = 0.0;
            int unfrozenCount = 0;

            for (int idx : line.itemIndices) {
                const FlexItem &fi = items[idx];
                if (!fi.frozen) {
                    ++unfrozenCount;
                    if (growing) {
                        sumFlexFactors += fi.flexGrow;
                    } else {
                        sumFlexFactors += fi.flexShrink;
                        sumScaledShrink += fi.flexShrink * qMax(1.0, fi.baseSize);
                    }
                }
            }
            if (unfrozenCount == 0) {
                break;
            }

            double remainingFree = lineTargetMain - totalGaps;
            for (int idx : line.itemIndices) {
                const FlexItem &fi = items[idx];
                remainingFree -= (fi.frozen ? fi.targetMain : fi.baseSize) + fi.mainStartMargin + fi.mainEndMargin;
            }

            if (sumFlexFactors < 1.0 && sumFlexFactors > 0.0) {
                double scaledInitial = initialFreeSpace * sumFlexFactors;
                if (std::fabs(scaledInitial) < std::fabs(remainingFree)) {
                    remainingFree = scaledInitial;
                }
            }

            if (growing && remainingFree > 0.0 && sumFlexFactors > 0.0) {
                for (int idx : line.itemIndices) {
                    FlexItem &fi = items[idx];
                    if (!fi.frozen) {
                        fi.targetMain = fi.baseSize + remainingFree * (fi.flexGrow / sumFlexFactors);
                    }
                }
            } else if (!growing && remainingFree < 0.0 && sumScaledShrink > 0.0) {
                for (int idx : line.itemIndices) {
                    FlexItem &fi = items[idx];
                    if (!fi.frozen) {
                        double ratio = (fi.flexShrink * qMax(1.0, fi.baseSize)) / sumScaledShrink;
                        fi.targetMain = fi.baseSize + remainingFree * ratio;
                    }
                }
            } else {
                for (int idx : line.itemIndices) {
                    FlexItem &fi = items[idx];
                    if (!fi.frozen) {
                        fi.targetMain = fi.baseSize;
                    }
                }
            }

            // Check min/max violations
            double totalViolation = 0.0;
            QVector<int> minViolators;
            QVector<int> maxViolators;
            for (int idx : line.itemIndices) {
                FlexItem &fi = items[idx];
                if (fi.frozen) {
                    continue;
                }
                double unclamped = fi.targetMain;
                double clamped = qBound(fi.minMain, unclamped, fi.maxMain);
                if (clamped > unclamped + 1e-6) {
                    minViolators.append(idx);
                } else if (clamped < unclamped - 1e-6) {
                    maxViolators.append(idx);
                }
                totalViolation += (clamped - unclamped);
                fi.targetMain = clamped;
            }

            if (std::fabs(totalViolation) < 1e-6) {
                for (int idx : line.itemIndices) {
                    items[idx].frozen = true;
                }
                break;
            } else if (totalViolation > 0.0) {
                for (int idx : minViolators) {
                    items[idx].frozen = true;
                }
            } else {
                for (int idx : maxViolators) {
                    items[idx].frozen = true;
                }
            }
        }

        // Commit rounded integer main sizes
        double mainUsed = totalGaps;
        for (int idx : line.itemIndices) {
            FlexItem &fi = items[idx];
            fi.resolvedMain = qMax(0, static_cast<int>(std::lround(fi.targetMain)));
            mainUsed += fi.resolvedMain + fi.mainStartMargin + fi.mainEndMargin;
        }
        line.mainExtent = static_cast<int>(std::lround(mainUsed));
    }

    // 5. Lay out each item at its resolved main size & compute line cross sizes (W3C §9.4)
    for (int li = 0; li < lines.size(); ++li) {
        FlexLine &line = lines[li];
        int maxCross = 0;
        int maxAscent = 0;
        int maxDescent = 0;
        bool hasBaselineItems = false;

        for (int idx : line.itemIndices) {
            FlexItem &fi = items[idx];
            RenderBox *box = fi.box;
            RenderStyle *cs = box->style();
            EAlignItems effAlign = (fi.alignSelf != AI_AUTO) ? fi.alignSelf : style()->alignItems();

            box->setMarginLeft(static_cast<short>(fi.marginLeft));
            box->setMarginRight(static_cast<short>(fi.marginRight));
            box->setMarginTop(static_cast<short>(fi.marginTop));
            box->setMarginBottom(static_cast<short>(fi.marginBottom));

            if (isRow) {
                box->setOverrideWidth(fi.resolvedMain);
                if (!cs->height().isAuto() && isLengthDefinite(cs->height(), availCross)) {
                    int h = resolveBorderBoxLength(box, cs->height(), qMax(0, availCross), false);
                    box->setOverrideHeight(h);
                } else {
                    box->clearOverrideHeight();
                }
            } else {
                box->setOverrideHeight(fi.resolvedMain);
                if (!cs->width().isAuto() && isLengthDefinite(cs->width(), innerWidth)) {
                    int w = resolveBorderBoxLength(box, cs->width(), innerWidth, true);
                    box->setOverrideWidth(w);
                } else if (effAlign == AI_STRETCH && !fi.autoCrossStart && !fi.autoCrossEnd) {
                    int stretchW = qMax(0, innerWidth - fi.marginLeft - fi.marginRight);
                    if (!cs->minWidth().isAuto() && isLengthDefinite(cs->minWidth(), innerWidth)) {
                        stretchW = qMax(stretchW, resolveBorderBoxLength(box, cs->minWidth(), innerWidth, true));
                    }
                    if (!cs->maxWidth().isAuto() && !cs->maxWidth().isUndefined() && isLengthDefinite(cs->maxWidth(), innerWidth)) {
                        stretchW = qMin(stretchW, resolveBorderBoxLength(box, cs->maxWidth(), innerWidth, true));
                    }
                    box->setOverrideWidth(stretchW);
                } else {
                    int natW = qMin(qMax(0, box->maxWidth()), qMax(0, innerWidth - fi.marginLeft - fi.marginRight));
                    box->setOverrideWidth(natW);
                }
            }

            box->setNeedsLayout(true, false);
            box->layout();

            fi.crossSize = isRow ? box->height() : box->width();
            int outerCross = fi.crossSize + fi.crossStartMargin + fi.crossEndMargin;
            maxCross = qMax(maxCross, outerCross);

            if (isRow && effAlign == AI_BASELINE && !fi.autoCrossStart && !fi.autoCrossEnd) {
                hasBaselineItems = true;
                int bl = box->getBaselineOfFirstLineBox();
                fi.baseline = (bl >= 0) ? (bl + fi.crossStartMargin) : (fi.crossSize + fi.crossStartMargin);
                maxAscent = qMax(maxAscent, fi.baseline);
                maxDescent = qMax(maxDescent, outerCross - fi.baseline);
            }
        }

        if (hasBaselineItems) {
            maxCross = qMax(maxCross, maxAscent + maxDescent);
        }
        line.crossSize = maxCross;
        line.maxAscent = maxAscent;
    }

    // Single-line definite cross size override (§9.4 step 8)
    if (lines.size() == 1 && availCross >= 0) {
        lines[0].crossSize = availCross;
    } else if (lines.size() > 1 && availCross >= 0 && style()->alignContent() == AC_STRETCH) {
        int totalLinesCross = crossGap * (lines.size() - 1);
        for (const FlexLine &l : lines) {
            totalLinesCross += l.crossSize;
        }
        int extra = availCross - totalLinesCross;
        if (extra > 0) {
            int perLine = extra / lines.size();
            int rem = extra % lines.size();
            for (int li = 0; li < lines.size(); ++li) {
                lines[li].crossSize += perLine + (li < rem ? 1 : 0);
            }
        }
    }

    // 6. Cross-axis stretch (align-items: stretch / align-self: stretch)
    for (int li = 0; li < lines.size(); ++li) {
        const FlexLine &line = lines[li];
        for (int idx : line.itemIndices) {
            FlexItem &fi = items[idx];
            RenderBox *box = fi.box;
            RenderStyle *cs = box->style();
            EAlignItems effAlign = (fi.alignSelf != AI_AUTO) ? fi.alignSelf : style()->alignItems();
            const Length &crossLen = isRow ? cs->height() : cs->width();

            if (effAlign == AI_STRETCH && crossLen.isAuto() && !fi.autoCrossStart && !fi.autoCrossEnd) {
                int targetCross = qMax(0, line.crossSize - fi.crossStartMargin - fi.crossEndMargin);
                const Length &minCLen = isRow ? cs->minHeight() : cs->minWidth();
                const Length &maxCLen = isRow ? cs->maxHeight() : cs->maxWidth();
                if (!minCLen.isAuto() && isLengthDefinite(minCLen, line.crossSize)) {
                    targetCross = qMax(targetCross, resolveBorderBoxLength(box, minCLen, line.crossSize, !isRow));
                }
                if (!maxCLen.isAuto() && !maxCLen.isUndefined() && isLengthDefinite(maxCLen, line.crossSize)) {
                    targetCross = qMin(targetCross, resolveBorderBoxLength(box, maxCLen, line.crossSize, !isRow));
                }
                if (targetCross != fi.crossSize) {
                    if (isRow) {
                        box->setOverrideHeight(targetCross);
                    } else {
                        box->setOverrideWidth(targetCross);
                    }
                    box->setNeedsLayout(true, false);
                    box->layout();
                    fi.crossSize = isRow ? box->height() : box->width();
                }
            }
        }
    }

    // 7. Compute cross-axis line positions (align-content & wrap-reverse)
    int totalLinesCross = lines.isEmpty() ? 0 : crossGap * (lines.size() - 1);
    for (const FlexLine &l : lines) {
        totalLinesCross += l.crossSize;
    }
    const int containerCross = (availCross >= 0) ? availCross : totalLinesCross;
    const int freeCross = qMax(0, containerCross - totalLinesCross);

    double crossCursor = 0.0;
    double crossBetween = 0.0;
    switch (style()->alignContent()) {
    case AC_FLEX_START:
    case AC_STRETCH:
        crossCursor = 0.0;
        break;
    case AC_FLEX_END:
        crossCursor = freeCross;
        break;
    case AC_CENTER:
        crossCursor = freeCross * 0.5;
        break;
    case AC_SPACE_BETWEEN:
        if (lines.size() > 1) {
            crossBetween = static_cast<double>(freeCross) / (lines.size() - 1);
        }
        break;
    case AC_SPACE_AROUND:
        if (!lines.isEmpty()) {
            crossBetween = static_cast<double>(freeCross) / lines.size();
            crossCursor = crossBetween * 0.5;
        }
        break;
    case AC_SPACE_EVENLY:
        if (!lines.isEmpty()) {
            crossBetween = static_cast<double>(freeCross) / (lines.size() + 1);
            crossCursor = crossBetween;
        }
        break;
    }

    int maxLineMainExtent = 0;

    // 8. Position every item along Main Axis (justify-content + auto margins) & Cross Axis (align-items/self)
    for (int li = 0; li < lines.size(); ++li) {
        const FlexLine &line = lines[li];
        const int count = line.itemIndices.size();
        const int lineCrossStart = isWrapReverse
                                       ? (containerCross - static_cast<int>(std::lround(crossCursor)) - line.crossSize)
                                       : static_cast<int>(std::lround(crossCursor));

        int usedMain = (count > 1) ? mainGap * (count - 1) : 0;
        int autoMainCount = 0;
        for (int idx : line.itemIndices) {
            const FlexItem &fi = items[idx];
            usedMain += fi.resolvedMain + fi.mainStartMargin + fi.mainEndMargin;
            if (fi.autoMainStart) ++autoMainCount;
            if (fi.autoMainEnd) ++autoMainCount;
        }

        const int containerMain = (availMain >= 0) ? availMain : usedMain;
        maxLineMainExtent = qMax(maxLineMainExtent, qMax(usedMain, containerMain));
        int freeMain = containerMain - usedMain;

        // Distribute positive free space to auto main margins (§9.5)
        if (freeMain > 0 && autoMainCount > 0) {
            int perAuto = freeMain / autoMainCount;
            int rem = freeMain % autoMainCount;
            for (int idx : line.itemIndices) {
                FlexItem &fi = items[idx];
                if (fi.autoMainStart) {
                    fi.mainStartMargin = perAuto + (rem > 0 ? 1 : 0);
                    if (rem > 0) --rem;
                }
                if (fi.autoMainEnd) {
                    fi.mainEndMargin = perAuto + (rem > 0 ? 1 : 0);
                    if (rem > 0) --rem;
                }
            }
            freeMain = 0;
        }

        double mainCursor = 0.0;
        double mainBetween = 0.0;
        const int posFreeMain = qMax(0, freeMain);
        switch (style()->justifyContent()) {
        case JC_FLEX_START:
            mainCursor = 0.0;
            break;
        case JC_FLEX_END:
            mainCursor = freeMain;
            break;
        case JC_CENTER:
            mainCursor = freeMain * 0.5;
            break;
        case JC_SPACE_BETWEEN:
            if (count > 1 && posFreeMain > 0) {
                mainBetween = static_cast<double>(posFreeMain) / (count - 1);
            }
            break;
        case JC_SPACE_AROUND:
            if (count > 0 && posFreeMain > 0) {
                mainBetween = static_cast<double>(posFreeMain) / count;
                mainCursor = mainBetween * 0.5;
            }
            break;
        case JC_SPACE_EVENLY:
            if (count > 0 && posFreeMain > 0) {
                mainBetween = static_cast<double>(posFreeMain) / (count + 1);
                mainCursor = mainBetween;
            }
            break;
        }

        for (int k = 0; k < count; ++k) {
            FlexItem &fi = items[line.itemIndices[k]];
            RenderBox *box = fi.box;

            // Main-axis coordinate (relative to container inner main-start)
            double itemMainPos = mainCursor + fi.mainStartMargin;
            int mainCoord = static_cast<int>(std::lround(itemMainPos));
            if (isMainReverse) {
                mainCoord = containerMain - mainCoord - fi.resolvedMain;
            }
            mainCursor += fi.mainStartMargin + fi.resolvedMain + fi.mainEndMargin + mainGap + mainBetween;

            // Cross-axis coordinate (relative to lineCrossStart)
            int freeItemCross = line.crossSize - fi.crossSize - fi.crossStartMargin - fi.crossEndMargin;
            int crossOffset = fi.crossStartMargin;
            if (fi.autoCrossStart && fi.autoCrossEnd) {
                crossOffset = qMax(0, freeItemCross) / 2;
            } else if (fi.autoCrossStart) {
                crossOffset = qMax(0, freeItemCross);
            } else if (fi.autoCrossEnd) {
                crossOffset = fi.crossStartMargin;
            } else {
                EAlignItems effAlign = (fi.alignSelf != AI_AUTO) ? fi.alignSelf : style()->alignItems();
                switch (effAlign) {
                case AI_FLEX_START:
                case AI_STRETCH:
                case AI_AUTO:
                    crossOffset = fi.crossStartMargin;
                    break;
                case AI_FLEX_END:
                    crossOffset = line.crossSize - fi.crossSize - fi.crossEndMargin;
                    break;
                case AI_CENTER:
                    crossOffset = fi.crossStartMargin + freeItemCross / 2;
                    break;
                case AI_BASELINE:
                    if (isRow) {
                        crossOffset = line.maxAscent - (fi.baseline - fi.crossStartMargin);
                    } else {
                        crossOffset = fi.crossStartMargin;
                    }
                    break;
                }
            }

            int x = isRow ? (padLeft + mainCoord) : (padLeft + lineCrossStart + crossOffset);
            int y = isRow ? (padTop + lineCrossStart + crossOffset) : (padTop + mainCoord);

            // Persist resolved margins on the child box
            if (isRow) {
                box->setMarginLeft(static_cast<short>(fi.mainStartMargin));
                box->setMarginRight(static_cast<short>(fi.mainEndMargin));
            } else {
                box->setMarginTop(static_cast<short>(fi.mainStartMargin));
                box->setMarginBottom(static_cast<short>(fi.mainEndMargin));
            }

            box->setPos(x, y);

            // Update container overflow bounds
            m_overflowWidth = qMax(m_overflowWidth, x + box->rightmostPosition(true, true));
            m_overflowHeight = qMax(m_overflowHeight, y + box->lowestPosition(true, true));
            m_overflowLeft = qMin(m_overflowLeft, x + box->leftmostPosition(true, true));
            m_overflowTop = qMin(m_overflowTop, y + box->highestPosition(true, true));
        }

        crossCursor += line.crossSize + crossGap + crossBetween;
    }

    // 9. Finalize container height
    if (hasDefiniteHeight) {
        m_height = definiteInnerHeight + padTop + padBottom;
    } else {
        int contentHeight = isRow ? containerCross : maxLineMainExtent;
        m_height = contentHeight + padTop + padBottom;
        int minH = calcHeightUsing(style()->minHeight());
        int maxH = style()->maxHeight().isUndefined() ? m_height : calcHeightUsing(style()->maxHeight());
        if (maxH != -1) {
            m_height = qMin(m_height, maxH);
        }
        if (minH != -1) {
            m_height = qMax(m_height, minH);
        }
    }

    m_overflowWidth = qMax(m_overflowWidth, static_cast<int>(m_width));
    m_overflowHeight = qMax(m_overflowHeight, m_height);
}

} // namespace khtml
