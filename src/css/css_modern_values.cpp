/*
 * Hooda Browser — Modern CSS Value Parsers
 * (CSS Grid tracks/placement, box-shadow, linear/radial-gradient, transform)
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#include "css/css_modern_values.h"
#include "rendering/font.h"

#include <QStringList>
#include <QtGlobal>
#include <cmath>

namespace DOM
{

namespace
{

static QStringList splitTopLevel(const QString &input, QChar sep)
{
    QStringList out;
    const int n = input.size();
    int depth = 0;
    int start = 0;
    for (int i = 0; i < n; ++i) {
        QChar c = input.at(i);
        if (c == QLatin1Char('(')) {
            ++depth;
        } else if (c == QLatin1Char(')') && depth > 0) {
            --depth;
        } else if (depth == 0 && ((sep.isNull() && c.isSpace()) || (!sep.isNull() && c == sep))) {
            QString part = input.mid(start, i - start).trimmed();
            if (!part.isEmpty()) {
                out.append(part);
            }
            start = i + 1;
        }
    }
    QString tail = input.mid(start).trimmed();
    if (!tail.isEmpty()) {
        out.append(tail);
    }
    return out;
}

static bool parseCSSLengthOrPercent(const QString &token, const CalcEvalContext &ctx, khtml::Length &outLen)
{
    QString t = token.trimmed();
    if (t.isEmpty()) return false;
    if (isCalcFunctionText(t)) {
        CalcResult r = evaluateCalcExpression(t, ctx);
        if (!r.valid) return false;
        outLen = r.toLength();
        return true;
    }
    // Wrap single length/percent in calc() evaluator to reuse all unit conversions cleanly!
    CalcResult r = evaluateCalcExpression(QStringLiteral("calc(") + t + QLatin1Char(')'), ctx);
    if (!r.valid) return false;
    if (r.isNumber && std::fabs(r.pixels) > 1e-9) {
        return false; // non-zero unitless number is not a length
    }
    outLen = r.toLength();
    return true;
}

static bool parseCSSLengthPx(const QString &token, const CalcEvalContext &ctx, double &outPx)
{
    QString t = token.trimmed();
    if (t.isEmpty()) return false;
    QString expr = isCalcFunctionText(t) ? t : (QStringLiteral("calc(") + t + QLatin1Char(')'));
    CalcResult r = evaluateCalcExpression(expr, ctx);
    if (!r.valid) return false;
    if (r.isNumber && std::fabs(r.pixels) > 1e-9) return false;
    outPx = r.pixels;
    return true;
}

static double parseAngleDeg(const QString &token, bool &ok)
{
    ok = false;
    QString t = token.trimmed().toLower();
    if (t.endsWith(QLatin1String("deg"))) {
        double v = t.left(t.size() - 3).toDouble(&ok);
        return v;
    }
    if (t.endsWith(QLatin1String("turn"))) {
        double v = t.left(t.size() - 4).toDouble(&ok);
        return v * 360.0;
    }
    if (t.endsWith(QLatin1String("rad"))) {
        double v = t.left(t.size() - 3).toDouble(&ok);
        return v * (180.0 / 3.14159265358979323846);
    }
    if (t.endsWith(QLatin1String("grad"))) {
        double v = t.left(t.size() - 4).toDouble(&ok);
        return v * 0.9;
    }
    double v = t.toDouble(&ok);
    if (ok && std::fabs(v) < 1e-9) {
        return 0.0;
    }
    ok = false;
    return 0.0;
}

} // anonymous namespace

bool parseModernCSSColor(const QString &token, const khtml::RenderStyle *style, QColor &outColor)
{
    QString t = token.trimmed();
    if (t.isEmpty()) return false;
    QString tl = t.toLower();

    if (tl == QLatin1String("transparent")) {
        outColor = QColor(0, 0, 0, 0);
        return true;
    }
    if (tl == QLatin1String("currentcolor")) {
        outColor = style ? style->color() : QColor(Qt::black);
        return true;
    }

    if (tl.startsWith(QLatin1String("rgb(")) || tl.startsWith(QLatin1String("rgba("))) {
        int open = t.indexOf(QLatin1Char('('));
        int close = t.lastIndexOf(QLatin1Char(')'));
        if (open > 0 && close > open) {
            QString inner = t.mid(open + 1, close - open - 1).trimmed();
            QStringList parts;
            if (inner.contains(QLatin1Char(','))) {
                parts = splitTopLevel(inner, QLatin1Char(','));
            } else {
                int slash = inner.indexOf(QLatin1Char('/'));
                if (slash >= 0) {
                    parts = splitTopLevel(inner.left(slash), QChar());
                    parts.append(inner.mid(slash + 1).trimmed());
                } else {
                    parts = splitTopLevel(inner, QChar());
                }
            }
            if (parts.size() == 3 || parts.size() == 4) {
                auto parseChan = [](const QString &s, bool &ok) -> int {
                    QString p = s.trimmed();
                    if (p.endsWith(QLatin1Char('%'))) {
                        double v = p.left(p.size() - 1).toDouble(&ok);
                        return qBound(0, static_cast<int>(std::lround(v * 2.55)), 255);
                    }
                    double v = p.toDouble(&ok);
                    return qBound(0, static_cast<int>(std::lround(v)), 255);
                };
                bool ok1 = false, ok2 = false, ok3 = false;
                int r = parseChan(parts[0], ok1);
                int g = parseChan(parts[1], ok2);
                int b = parseChan(parts[2], ok3);
                int a = 255;
                if (parts.size() == 4) {
                    QString ap = parts[3].trimmed();
                    bool ok4 = false;
                    if (ap.endsWith(QLatin1Char('%'))) {
                        double v = ap.left(ap.size() - 1).toDouble(&ok4);
                        a = qBound(0, static_cast<int>(std::lround(v * 2.55)), 255);
                    } else {
                        double v = ap.toDouble(&ok4);
                        a = qBound(0, static_cast<int>(std::lround(v * 255.0)), 255);
                    }
                    if (!ok4) return false;
                }
                if (ok1 && ok2 && ok3) {
                    outColor = QColor(r, g, b, a);
                    return true;
                }
            }
        }
        return false;
    }

    if (t.startsWith(QLatin1Char('#'))) {
        QString hex = t.mid(1);
        if (hex.size() == 8) {
            bool ok = false;
            quint32 rgba = hex.toUInt(&ok, 16);
            if (ok) {
                outColor = QColor((rgba >> 24) & 0xFF, (rgba >> 16) & 0xFF, (rgba >> 8) & 0xFF, rgba & 0xFF);
                return true;
            }
        } else if (hex.size() == 4) {
            bool ok = false;
            quint32 rgba = hex.toUInt(&ok, 16);
            if (ok) {
                int r = ((rgba >> 12) & 0xF) * 17;
                int g = ((rgba >> 8) & 0xF) * 17;
                int b = ((rgba >> 4) & 0xF) * 17;
                int a = (rgba & 0xF) * 17;
                outColor = QColor(r, g, b, a);
                return true;
            }
        }
    }

    QColor c(t);
    if (c.isValid()) {
        outColor = c;
        return true;
    }
    return false;
}

bool parseCSSGradient(const QString &expr, const khtml::RenderStyle *style, khtml::CSSGradientData &outGrad)
{
    QString s = expr.trimmed();
    int open = s.indexOf(QLatin1Char('('));
    int close = s.lastIndexOf(QLatin1Char(')'));
    if (open <= 0 || close <= open) return false;

    QString fn = s.left(open).trimmed().toLower();
    if (fn == QLatin1String("linear-gradient") || fn == QLatin1String("repeating-linear-gradient") ||
        fn == QLatin1String("-webkit-linear-gradient")) {
        outGrad.type = khtml::GRAD_LINEAR;
    } else if (fn == QLatin1String("radial-gradient") || fn == QLatin1String("repeating-radial-gradient") ||
               fn == QLatin1String("-webkit-radial-gradient")) {
        outGrad.type = khtml::GRAD_RADIAL;
    } else {
        return false;
    }

    outGrad.angleDeg = 180.0; // default top-to-bottom
    outGrad.stops.clear();

    QString inner = s.mid(open + 1, close - open - 1).trimmed();
    QStringList args = splitTopLevel(inner, QLatin1Char(','));
    if (args.size() < 2) return false;

    int stopStartIdx = 0;
    QString first = args[0].trimmed().toLower();
    if (outGrad.type == khtml::GRAD_LINEAR) {
        bool angleOk = false;
        double ang = parseAngleDeg(first, angleOk);
        if (angleOk) {
            outGrad.angleDeg = ang;
            stopStartIdx = 1;
        } else if (first.startsWith(QLatin1String("to "))) {
            QString dir = first.mid(3).simplified();
            if (dir == QLatin1String("top")) outGrad.angleDeg = 0.0;
            else if (dir == QLatin1String("right")) outGrad.angleDeg = 90.0;
            else if (dir == QLatin1String("bottom")) outGrad.angleDeg = 180.0;
            else if (dir == QLatin1String("left")) outGrad.angleDeg = 270.0;
            else if (dir == QLatin1String("top right") || dir == QLatin1String("right top")) outGrad.angleDeg = 45.0;
            else if (dir == QLatin1String("bottom right") || dir == QLatin1String("right bottom")) outGrad.angleDeg = 135.0;
            else if (dir == QLatin1String("bottom left") || dir == QLatin1String("left bottom")) outGrad.angleDeg = 225.0;
            else if (dir == QLatin1String("top left") || dir == QLatin1String("left top")) outGrad.angleDeg = 315.0;
            stopStartIdx = 1;
        }
    } else if (outGrad.type == khtml::GRAD_RADIAL) {
        // Optional shape/size/position argument like "circle at center"
        QColor testColor;
        QStringList firstToks = splitTopLevel(args[0], QChar());
        if (!firstToks.isEmpty() && !parseModernCSSColor(firstToks[0], style, testColor)) {
            stopStartIdx = 1;
        }
    }

    for (int i = stopStartIdx; i < args.size(); ++i) {
        QStringList toks = splitTopLevel(args[i], QChar());
        if (toks.isEmpty()) continue;
        QColor c;
        if (!parseModernCSSColor(toks[0], style, c)) {
            return false;
        }
        double pos = -1.0;
        if (toks.size() >= 2 && toks[1].endsWith(QLatin1Char('%'))) {
            bool ok = false;
            double pct = toks[1].left(toks[1].size() - 1).toDouble(&ok);
            if (ok) pos = qBound(0.0, pct / 100.0, 1.0);
        }
        khtml::GradientStop st;
        st.color = c;
        st.position = pos;
        outGrad.stops.append(st);
    }

    if (outGrad.stops.size() < 2) {
        outGrad.type = khtml::GRAD_NONE;
        outGrad.stops.clear();
        return false;
    }

    // Fill in automatic stop positions
    if (outGrad.stops.first().position < 0.0) outGrad.stops.first().position = 0.0;
    if (outGrad.stops.last().position < 0.0) outGrad.stops.last().position = 1.0;
    int n = outGrad.stops.size();
    for (int i = 1; i < n - 1; ++i) {
        if (outGrad.stops[i].position < 0.0) {
            int j = i + 1;
            while (j < n && outGrad.stops[j].position < 0.0) ++j;
            double p0 = outGrad.stops[i - 1].position;
            double p1 = outGrad.stops[j].position;
            int span = j - (i - 1);
            for (int k = i; k < j; ++k) {
                outGrad.stops[k].position = p0 + (p1 - p0) * (static_cast<double>(k - (i - 1)) / span);
            }
            i = j;
        }
    }

    return true;
}

bool parseCSSBoxShadow(const QString &raw, const CalcEvalContext &ctx, khtml::BoxShadowData *&outHead)
{
    outHead = nullptr;
    QString trimmed = raw.trimmed();
    if (trimmed.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0) {
        return true;
    }

    QStringList items = splitTopLevel(trimmed, QLatin1Char(','));
    if (items.isEmpty()) return false;

    khtml::BoxShadowData *tail = nullptr;
    for (const QString &item : items) {
        QStringList toks = splitTopLevel(item, QChar());
        if (toks.size() < 2) {
            delete outHead;
            outHead = nullptr;
            return false;
        }
        bool inset = false;
        QColor color;
        bool hasColor = false;
        double nums[4] = {0.0, 0.0, 0.0, 0.0};
        int numCount = 0;

        for (const QString &tok : toks) {
            if (tok.compare(QLatin1String("inset"), Qt::CaseInsensitive) == 0) {
                inset = true;
                continue;
            }
            double px = 0.0;
            if (numCount < 4 && parseCSSLengthPx(tok, ctx, px)) {
                nums[numCount++] = px;
                continue;
            }
            QColor c;
            if (!hasColor && parseModernCSSColor(tok, ctx.style, c)) {
                color = c;
                hasColor = true;
                continue;
            }
            delete outHead;
            outHead = nullptr;
            return false;
        }

        if (numCount < 2) {
            delete outHead;
            outHead = nullptr;
            return false;
        }
        if (!hasColor) {
            color = ctx.style ? ctx.style->color() : QColor(0, 0, 0, 128);
        }

        auto *node = new khtml::BoxShadowData(
            static_cast<int>(std::lround(nums[0])),
            static_cast<int>(std::lround(nums[1])),
            qMax(0, static_cast<int>(std::lround(nums[2]))),
            static_cast<int>(std::lround(nums[3])),
            color,
            inset);
        if (!outHead) {
            outHead = tail = node;
        } else {
            tail->next = node;
            tail = node;
        }
    }
    return outHead != nullptr;
}

bool parseCSSTransform(const QString &raw, const CalcEvalContext &ctx, QVector<khtml::TransformOp> &outOps)
{
    outOps.clear();
    QString trimmed = raw.trimmed();
    if (trimmed.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0) {
        return true;
    }

    QStringList toks = splitTopLevel(trimmed, QChar());
    for (const QString &tok : toks) {
        int open = tok.indexOf(QLatin1Char('('));
        int close = tok.lastIndexOf(QLatin1Char(')'));
        if (open <= 0 || close <= open) return false;

        QString fn = tok.left(open).trimmed().toLower();
        QStringList args = splitTopLevel(tok.mid(open + 1, close - open - 1), QLatin1Char(','));
        if (args.isEmpty()) return false;

        khtml::TransformOp op;
        if (fn == QLatin1String("translate") || fn == QLatin1String("translate3d")) {
            op.kind = khtml::TransformOp::Translate;
            if (!parseCSSLengthOrPercent(args[0], ctx, op.tx)) return false;
            if (args.size() >= 2) {
                if (!parseCSSLengthOrPercent(args[1], ctx, op.ty)) return false;
            } else {
                op.ty = khtml::Length(0, khtml::Fixed);
            }
            outOps.append(op);
        } else if (fn == QLatin1String("translatex")) {
            op.kind = khtml::TransformOp::Translate;
            if (!parseCSSLengthOrPercent(args[0], ctx, op.tx)) return false;
            op.ty = khtml::Length(0, khtml::Fixed);
            outOps.append(op);
        } else if (fn == QLatin1String("translatey")) {
            op.kind = khtml::TransformOp::Translate;
            op.tx = khtml::Length(0, khtml::Fixed);
            if (!parseCSSLengthOrPercent(args[0], ctx, op.ty)) return false;
            outOps.append(op);
        } else if (fn == QLatin1String("scale")) {
            op.kind = khtml::TransformOp::Scale;
            bool ok1 = false, ok2 = true;
            op.sx = args[0].toDouble(&ok1);
            op.sy = (args.size() >= 2) ? args[1].toDouble(&ok2) : op.sx;
            if (!ok1 || !ok2) return false;
            outOps.append(op);
        } else if (fn == QLatin1String("scalex")) {
            op.kind = khtml::TransformOp::Scale;
            bool ok = false;
            op.sx = args[0].toDouble(&ok);
            op.sy = 1.0;
            if (!ok) return false;
            outOps.append(op);
        } else if (fn == QLatin1String("scaley")) {
            op.kind = khtml::TransformOp::Scale;
            bool ok = false;
            op.sx = 1.0;
            op.sy = args[0].toDouble(&ok);
            if (!ok) return false;
            outOps.append(op);
        } else if (fn == QLatin1String("rotate") || fn == QLatin1String("rotatez")) {
            op.kind = khtml::TransformOp::Rotate;
            bool ok = false;
            op.angleDeg = parseAngleDeg(args[0], ok);
            if (!ok) return false;
            outOps.append(op);
        } else {
            // Gracefully ignore unsupported 3D/skew functions without dropping valid transforms
            continue;
        }
    }
    return true;
}

bool parseSingleGridTrack(const QString &token, const CalcEvalContext &ctx, khtml::GridTrackSize &outTrack)
{
    QString t = token.trimmed();
    QString tl = t.toLower();
    if (tl == QLatin1String("auto") || tl == QLatin1String("min-content") || tl == QLatin1String("max-content")) {
        outTrack = khtml::GridTrackSize();
        outTrack.kind = khtml::GridTrackSize::Auto;
        return true;
    }
    if (tl.endsWith(QLatin1String("fr"))) {
        bool ok = false;
        double fr = tl.left(tl.size() - 2).toDouble(&ok);
        if (ok && fr >= 0.0) {
            outTrack = khtml::GridTrackSize();
            outTrack.kind = khtml::GridTrackSize::Fr;
            outTrack.fr = fr;
            return true;
        }
        return false;
    }
    if (tl.startsWith(QLatin1String("minmax(")) && t.endsWith(QLatin1Char(')'))) {
        QString inner = t.mid(7, t.size() - 8);
        QStringList args = splitTopLevel(inner, QLatin1Char(','));
        if (args.size() != 2) return false;

        outTrack = khtml::GridTrackSize();
        outTrack.kind = khtml::GridTrackSize::MinMax;

        QString minTok = args[0].trimmed().toLower();
        if (minTok == QLatin1String("auto") || minTok == QLatin1String("min-content") || minTok == QLatin1String("max-content")) {
            outTrack.minLen = khtml::Length(0, khtml::Fixed);
        } else if (!parseCSSLengthOrPercent(args[0], ctx, outTrack.minLen)) {
            return false;
        }

        QString maxTok = args[1].trimmed().toLower();
        if (maxTok.endsWith(QLatin1String("fr"))) {
            bool ok = false;
            double fr = maxTok.left(maxTok.size() - 2).toDouble(&ok);
            if (!ok || fr < 0.0) return false;
            outTrack.maxFr = fr;
        } else if (maxTok == QLatin1String("auto") || maxTok == QLatin1String("max-content")) {
            outTrack.maxLen = khtml::Length(khtml::Auto);
        } else if (!parseCSSLengthOrPercent(args[1], ctx, outTrack.maxLen)) {
            return false;
        }
        return true;
    }

    khtml::Length len;
    if (parseCSSLengthOrPercent(t, ctx, len)) {
        outTrack = khtml::GridTrackSize();
        outTrack.kind = khtml::GridTrackSize::LengthTrack;
        outTrack.length = len;
        return true;
    }
    return false;
}

bool parseGridTrackList(const QString &raw, const CalcEvalContext &ctx,
                        QVector<khtml::GridTrackSize> &outTracks,
                        bool &outAutoRepeat, bool &outAutoFit, khtml::GridTrackSize &outAutoTrack)
{
    outTracks.clear();
    outAutoRepeat = false;
    outAutoFit = false;
    outAutoTrack = khtml::GridTrackSize();

    QString trimmed = raw.trimmed();
    if (trimmed.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0) {
        return true;
    }

    QStringList toks = splitTopLevel(trimmed, QChar());
    for (const QString &tok : toks) {
        // Ignore named line brackets like [header-start]
        if (tok.startsWith(QLatin1Char('[')) && tok.endsWith(QLatin1Char(']'))) {
            continue;
        }
        QString tl = tok.toLower();
        if (tl.startsWith(QLatin1String("repeat(")) && tok.endsWith(QLatin1Char(')'))) {
            QString inner = tok.mid(7, tok.size() - 8);
            QStringList parts = splitTopLevel(inner, QLatin1Char(','));
            if (parts.size() != 2) return false;
            QString countStr = parts[0].trimmed().toLower();
            QStringList repToks = splitTopLevel(parts[1], QChar());
            if (repToks.isEmpty()) return false;

            if (countStr == QLatin1String("auto-fill") || countStr == QLatin1String("auto-fit")) {
                khtml::GridTrackSize t;
                if (!parseSingleGridTrack(repToks[0], ctx, t)) return false;
                outAutoRepeat = true;
                outAutoFit = (countStr == QLatin1String("auto-fit"));
                outAutoTrack = t;
                continue;
            }

            bool ok = false;
            int count = countStr.toInt(&ok);
            if (!ok || count <= 0 || count > 256) return false;
            QVector<khtml::GridTrackSize> sub;
            for (const QString &rt : repToks) {
                if (rt.startsWith(QLatin1Char('[')) && rt.endsWith(QLatin1Char(']'))) continue;
                khtml::GridTrackSize t;
                if (!parseSingleGridTrack(rt, ctx, t)) return false;
                sub.append(t);
            }
            for (int r = 0; r < count; ++r) {
                for (const auto &t : sub) {
                    outTracks.append(t);
                }
            }
            continue;
        }

        khtml::GridTrackSize t;
        if (!parseSingleGridTrack(tok, ctx, t)) {
            return false;
        }
        outTracks.append(t);
    }

    return !outTracks.isEmpty() || outAutoRepeat;
}

bool parseGridLineSingle(const QString &raw, int &outLine, int &outSpan)
{
    outLine = 0;
    outSpan = 0;
    QString t = raw.trimmed().toLower();
    if (t.isEmpty() || t == QLatin1String("auto")) {
        return true;
    }
    if (t.startsWith(QLatin1String("span"))) {
        QStringList toks = splitTopLevel(t, QChar());
        if (toks.size() == 2 && toks[0] == QLatin1String("span")) {
            bool ok = false;
            int sp = toks[1].toInt(&ok);
            if (ok && sp > 0) {
                outSpan = sp;
                return true;
            }
        }
        return false;
    }
    bool ok = false;
    int line = t.toInt(&ok);
    if (ok && line != 0) {
        outLine = line;
        return true;
    }
    return false;
}

bool parseGridLineShorthand(const QString &raw, int &outStart, int &outEnd, int &outSpan)
{
    outStart = 0;
    outEnd = 0;
    outSpan = 0;
    QStringList halves = splitTopLevel(raw, QLatin1Char('/'));
    if (halves.size() == 1) {
        return parseGridLineSingle(halves[0], outStart, outSpan);
    }
    if (halves.size() == 2) {
        int sLine = 0, sSpan = 0;
        int eLine = 0, eSpan = 0;
        if (!parseGridLineSingle(halves[0], sLine, sSpan)) return false;
        if (!parseGridLineSingle(halves[1], eLine, eSpan)) return false;
        outStart = sLine;
        outEnd = eLine;
        outSpan = (eSpan > 0) ? eSpan : sSpan;
        return true;
    }
    return false;
}

} // namespace DOM
