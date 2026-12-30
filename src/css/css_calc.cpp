/*
 * Neo Nexus — CSS Custom Properties (var()) and CSS Math Functions (calc/min/max/clamp)
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#include "css/css_calc.h"
#include "rendering/render_style.h"
#include "rendering/font.h"

#include <QSet>
#include <QVector>
#include <QtGlobal>
#include <cmath>

namespace DOM
{

khtml::Length CalcResult::toLength() const
{
    if (!valid) {
        return khtml::Length();
    }
    if (std::fabs(percent) < 1e-6) {
        return khtml::Length(static_cast<int>(std::lround(pixels)), khtml::Fixed);
    }
    if (std::fabs(pixels) < 1e-6) {
        return khtml::Length(percent, khtml::Percent);
    }
    return khtml::Length(percent, pixels, khtml::Calculated);
}

static bool isIdentChar(QChar c)
{
    return c.isLetterOrNumber() || c == QLatin1Char('-') || c == QLatin1Char('_') || c.unicode() >= 0x80;
}

bool isCalcFunctionText(const QString &text)
{
    QString trimmed = text.trimmed();
    if (!trimmed.endsWith(QLatin1Char(')'))) {
        return false;
    }
    int openIdx = trimmed.indexOf(QLatin1Char('('));
    if (openIdx <= 0) {
        return false;
    }
    QString fn = trimmed.left(openIdx).toLower();
    return fn == QLatin1String("calc") ||
           fn == QLatin1String("min") ||
           fn == QLatin1String("max") ||
           fn == QLatin1String("clamp");
}

bool containsVarFunction(const QString &text)
{
    const int n = text.size();
    for (int i = 0; i < n; ++i) {
        QChar ch = text.at(i);
        // Skip strings
        if (ch == QLatin1Char('"') || ch == QLatin1Char('\'')) {
            QChar quote = ch;
            ++i;
            while (i < n) {
                if (text.at(i) == QLatin1Char('\\') && i + 1 < n) {
                    i += 2;
                    continue;
                }
                if (text.at(i) == quote) {
                    break;
                }
                ++i;
            }
            continue;
        }
        // Skip comments
        if (ch == QLatin1Char('/') && i + 1 < n && text.at(i + 1) == QLatin1Char('*')) {
            i += 2;
            while (i + 1 < n && !(text.at(i) == QLatin1Char('*') && text.at(i + 1) == QLatin1Char('/'))) {
                ++i;
            }
            ++i;
            continue;
        }
        if ((ch == QLatin1Char('v') || ch == QLatin1Char('V')) && i + 3 < n) {
            if (i > 0 && isIdentChar(text.at(i - 1))) {
                continue;
            }
            if ((text.at(i + 1) == QLatin1Char('a') || text.at(i + 1) == QLatin1Char('A')) &&
                (text.at(i + 2) == QLatin1Char('r') || text.at(i + 2) == QLatin1Char('R')) &&
                text.at(i + 3) == QLatin1Char('(')) {
                return true;
            }
        }
    }
    return false;
}

namespace
{

class CalcParser
{
public:
    CalcParser(const QString &input, const CalcEvalContext &ctx)
        : m_str(input), m_len(input.size()), m_pos(0), m_ctx(ctx)
    {}

    CalcResult parseTopLevel()
    {
        skipWS();
        CalcResult r = parseMathFuncOrExpr();
        skipWS();
        if (!r.valid || m_pos != m_len) {
            return CalcResult();
        }
        return r;
    }

private:
    const QString &m_str;
    int m_len;
    int m_pos;
    const CalcEvalContext &m_ctx;

    void skipWS()
    {
        while (m_pos < m_len) {
            QChar c = m_str.at(m_pos);
            if (c.isSpace()) {
                ++m_pos;
            } else if (c == QLatin1Char('/') && m_pos + 1 < m_len && m_str.at(m_pos + 1) == QLatin1Char('*')) {
                m_pos += 2;
                while (m_pos + 1 < m_len && !(m_str.at(m_pos) == QLatin1Char('*') && m_str.at(m_pos + 1) == QLatin1Char('/'))) {
                    ++m_pos;
                }
                if (m_pos + 1 < m_len) {
                    m_pos += 2;
                } else {
                    m_pos = m_len;
                }
            } else {
                break;
            }
        }
    }

    bool matchKeyword(const char *kw)
    {
        int start = m_pos;
        int i = 0;
        while (kw[i]) {
            if (start + i >= m_len) {
                return false;
            }
            if (m_str.at(start + i).toLower() != QLatin1Char(kw[i])) {
                return false;
            }
            ++i;
        }
        if (start + i < m_len && m_str.at(start + i) == QLatin1Char('(')) {
            m_pos = start + i + 1;
            return true;
        }
        return false;
    }

    CalcResult parseMathFuncOrExpr()
    {
        skipWS();
        if (matchKeyword("calc")) {
            CalcResult r = parseExpr();
            skipWS();
            if (!r.valid || m_pos >= m_len || m_str.at(m_pos) != QLatin1Char(')')) {
                return CalcResult();
            }
            ++m_pos;
            return r;
        }
        if (matchKeyword("min")) {
            return parseMinMax(true);
        }
        if (matchKeyword("max")) {
            return parseMinMax(false);
        }
        if (matchKeyword("clamp")) {
            return parseClamp();
        }
        return parseExpr();
    }

    static bool combineMinMax(const CalcResult &a, const CalcResult &b, bool isMin, CalcResult &out)
    {
        if (!a.valid || !b.valid) {
            return false;
        }
        if (a.isNumber && b.isNumber) {
            out = a;
            out.pixels = isMin ? qMin(a.pixels, b.pixels) : qMax(a.pixels, b.pixels);
            return true;
        }
        if (!a.isNumber && !b.isNumber) {
            // Exact comparison when percentages match (including both 0%).
            if (std::fabs(a.percent - b.percent) < 1e-6) {
                out = a;
                out.pixels = isMin ? qMin(a.pixels, b.pixels) : qMax(a.pixels, b.pixels);
                return true;
            }
            // Approximate comparison using viewport width as fallback reference if mixed %/px
            double ref = 1000.0;
            double va = a.pixels + (a.percent / 100.0) * ref;
            double vb = b.pixels + (b.percent / 100.0) * ref;
            out = (isMin ? (va <= vb) : (va >= vb)) ? a : b;
            return true;
        }
        return false;
    }

    CalcResult parseMinMax(bool isMin)
    {
        QVector<CalcResult> args;
        while (true) {
            CalcResult arg = parseExpr();
            if (!arg.valid) {
                return CalcResult();
            }
            args.append(arg);
            skipWS();
            if (m_pos < m_len && m_str.at(m_pos) == QLatin1Char(',')) {
                ++m_pos;
                continue;
            }
            if (m_pos < m_len && m_str.at(m_pos) == QLatin1Char(')')) {
                ++m_pos;
                break;
            }
            return CalcResult();
        }
        if (args.isEmpty()) {
            return CalcResult();
        }
        CalcResult acc = args[0];
        for (int i = 1; i < args.size(); ++i) {
            CalcResult next;
            if (!combineMinMax(acc, args[i], isMin, next)) {
                return CalcResult();
            }
            acc = next;
        }
        return acc;
    }

    CalcResult parseClamp()
    {
        CalcResult lo = parseExpr();
        skipWS();
        if (!lo.valid || m_pos >= m_len || m_str.at(m_pos) != QLatin1Char(',')) {
            return CalcResult();
        }
        ++m_pos;
        CalcResult mid = parseExpr();
        skipWS();
        if (!mid.valid || m_pos >= m_len || m_str.at(m_pos) != QLatin1Char(',')) {
            return CalcResult();
        }
        ++m_pos;
        CalcResult hi = parseExpr();
        skipWS();
        if (!hi.valid || m_pos >= m_len || m_str.at(m_pos) != QLatin1Char(')')) {
            return CalcResult();
        }
        ++m_pos;

        CalcResult clampedHi;
        if (!combineMinMax(mid, hi, true, clampedHi)) {
            return CalcResult();
        }
        CalcResult res;
        if (!combineMinMax(lo, clampedHi, false, res)) {
            return CalcResult();
        }
        return res;
    }

    CalcResult parseExpr()
    {
        CalcResult left = parseTerm();
        if (!left.valid) {
            return CalcResult();
        }

        while (true) {
            skipWS();
            if (m_pos >= m_len) {
                break;
            }
            QChar op = m_str.at(m_pos);
            if (op != QLatin1Char('+') && op != QLatin1Char('-')) {
                break;
            }
            ++m_pos;
            CalcResult right = parseTerm();
            if (!right.valid) {
                return CalcResult();
            }
            double sign = (op == QLatin1Char('+')) ? 1.0 : -1.0;
            if (left.isNumber && right.isNumber) {
                left.pixels += sign * right.pixels;
            } else if (!left.isNumber && !right.isNumber) {
                left.pixels += sign * right.pixels;
                left.percent += sign * right.percent;
            } else if (left.isNumber && std::fabs(left.pixels) < 1e-9) {
                left.isNumber = false;
                left.pixels = sign * right.pixels;
                left.percent = sign * right.percent;
            } else if (right.isNumber && std::fabs(right.pixels) < 1e-9) {
                // adding/subtracting 0 to a length is a no-op
            } else {
                return CalcResult();
            }
        }
        return left;
    }

    CalcResult parseTerm()
    {
        CalcResult left = parseFactor();
        if (!left.valid) {
            return CalcResult();
        }

        while (true) {
            skipWS();
            if (m_pos >= m_len) {
                break;
            }
            QChar op = m_str.at(m_pos);
            if (op != QLatin1Char('*') && op != QLatin1Char('/')) {
                break;
            }
            ++m_pos;
            CalcResult right = parseFactor();
            if (!right.valid) {
                return CalcResult();
            }
            if (op == QLatin1Char('*')) {
                if (left.isNumber && right.isNumber) {
                    left.pixels *= right.pixels;
                } else if (left.isNumber && !right.isNumber) {
                    double factor = left.pixels;
                    left.isNumber = false;
                    left.pixels = right.pixels * factor;
                    left.percent = right.percent * factor;
                } else if (!left.isNumber && right.isNumber) {
                    double factor = right.pixels;
                    left.pixels *= factor;
                    left.percent *= factor;
                } else {
                    // length * length is invalid in CSS calc()
                    return CalcResult();
                }
            } else { // '/'
                if (!right.isNumber || std::fabs(right.pixels) < 1e-12) {
                    return CalcResult();
                }
                double div = right.pixels;
                left.pixels /= div;
                left.percent /= div;
            }
        }
        return left;
    }

    CalcResult parseFactor()
    {
        skipWS();
        if (m_pos >= m_len) {
            return CalcResult();
        }

        QChar c = m_str.at(m_pos);
        if (c == QLatin1Char('+')) {
            ++m_pos;
            return parseFactor();
        }
        if (c == QLatin1Char('-')) {
            ++m_pos;
            CalcResult r = parseFactor();
            if (!r.valid) {
                return CalcResult();
            }
            r.pixels = -r.pixels;
            r.percent = -r.percent;
            return r;
        }
        if (c == QLatin1Char('(')) {
            ++m_pos;
            CalcResult r = parseExpr();
            skipWS();
            if (!r.valid || m_pos >= m_len || m_str.at(m_pos) != QLatin1Char(')')) {
                return CalcResult();
            }
            ++m_pos;
            return r;
        }
        if (c.isLetter()) {
            if (matchKeyword("calc")) {
                CalcResult r = parseExpr();
                skipWS();
                if (!r.valid || m_pos >= m_len || m_str.at(m_pos) != QLatin1Char(')')) {
                    return CalcResult();
                }
                ++m_pos;
                return r;
            }
            if (matchKeyword("min")) {
                return parseMinMax(true);
            }
            if (matchKeyword("max")) {
                return parseMinMax(false);
            }
            if (matchKeyword("clamp")) {
                return parseClamp();
            }
            return CalcResult();
        }

        return parseNumberOrDimension();
    }

    CalcResult parseNumberOrDimension()
    {
        skipWS();
        int start = m_pos;
        bool hasDigit = false;
        while (m_pos < m_len && m_str.at(m_pos).isDigit()) {
            hasDigit = true;
            ++m_pos;
        }
        if (m_pos < m_len && m_str.at(m_pos) == QLatin1Char('.')) {
            ++m_pos;
            while (m_pos < m_len && m_str.at(m_pos).isDigit()) {
                hasDigit = true;
                ++m_pos;
            }
        }
        if (!hasDigit) {
            return CalcResult();
        }
        // Optional scientific notation exponent
        if (m_pos < m_len && (m_str.at(m_pos) == QLatin1Char('e') || m_str.at(m_pos) == QLatin1Char('E'))) {
            int save = m_pos;
            ++m_pos;
            if (m_pos < m_len && (m_str.at(m_pos) == QLatin1Char('+') || m_str.at(m_pos) == QLatin1Char('-'))) {
                ++m_pos;
            }
            int expDigits = 0;
            while (m_pos < m_len && m_str.at(m_pos).isDigit()) {
                ++expDigits;
                ++m_pos;
            }
            if (expDigits == 0) {
                m_pos = save; // 'e' was actually start of 'em' / 'ex'
            }
        }

        bool ok = false;
        double num = m_str.mid(start, m_pos - start).toDouble(&ok);
        if (!ok || !std::isfinite(num)) {
            return CalcResult();
        }

        // Check for '%'
        if (m_pos < m_len && m_str.at(m_pos) == QLatin1Char('%')) {
            ++m_pos;
            CalcResult r;
            r.valid = true;
            r.isNumber = false;
            r.percent = num;
            return r;
        }

        // Check for unit identifier
        int unitStart = m_pos;
        while (m_pos < m_len && (m_str.at(m_pos).isLetter() || m_str.at(m_pos) == QLatin1Char('_'))) {
            ++m_pos;
        }
        if (m_pos == unitStart) {
            // Pure unitless number
            CalcResult r;
            r.valid = true;
            r.isNumber = true;
            r.pixels = num;
            return r;
        }

        QString unit = m_str.mid(unitStart, m_pos - unitStart).toLower();
        double dpiY = m_ctx.logicalDpiY > 0 ? static_cast<double>(m_ctx.logicalDpiY) : 96.0;
        if (dpiY < 96.0) {
            dpiY = 96.0;
        }

        double factor = 0.0;
        if (unit == QLatin1String("px")) {
            factor = 1.0;
        } else if (unit == QLatin1String("em")) {
            factor = m_ctx.style ? static_cast<double>(m_ctx.style->font().pixelSize()) : 16.0;
        } else if (unit == QLatin1String("rem")) {
            if (m_ctx.rootStyle) {
                factor = static_cast<double>(m_ctx.rootStyle->font().pixelSize());
            } else if (m_ctx.style) {
                factor = static_cast<double>(m_ctx.style->font().pixelSize());
            } else {
                factor = 16.0;
            }
        } else if (unit == QLatin1String("ex")) {
            factor = m_ctx.style ? static_cast<double>(m_ctx.style->htmlFont().xHeight()) : 8.0;
        } else if (unit == QLatin1String("ch")) {
            if (m_ctx.style) {
                int zw = m_ctx.style->htmlFont().zeroCharWidth();
                factor = (zw != -1) ? static_cast<double>(zw) : (0.5 * m_ctx.style->font().pixelSize());
            } else {
                factor = 8.0;
            }
        } else if (unit == QLatin1String("pt")) {
            factor = dpiY / 72.0;
        } else if (unit == QLatin1String("pc")) {
            factor = dpiY * 12.0 / 72.0;
        } else if (unit == QLatin1String("in")) {
            factor = dpiY;
        } else if (unit == QLatin1String("cm")) {
            factor = dpiY / 2.54;
        } else if (unit == QLatin1String("mm")) {
            factor = dpiY / 25.4;
        } else if (unit == QLatin1String("vw")) {
            factor = (m_ctx.viewportWidth > 0 ? m_ctx.viewportWidth : 1000) / 100.0;
        } else if (unit == QLatin1String("vh")) {
            factor = (m_ctx.viewportHeight > 0 ? m_ctx.viewportHeight : 800) / 100.0;
        } else if (unit == QLatin1String("vmin")) {
            int vw = m_ctx.viewportWidth > 0 ? m_ctx.viewportWidth : 1000;
            int vh = m_ctx.viewportHeight > 0 ? m_ctx.viewportHeight : 800;
            factor = qMin(vw, vh) / 100.0;
        } else if (unit == QLatin1String("vmax")) {
            int vw = m_ctx.viewportWidth > 0 ? m_ctx.viewportWidth : 1000;
            int vh = m_ctx.viewportHeight > 0 ? m_ctx.viewportHeight : 800;
            factor = qMax(vw, vh) / 100.0;
        } else {
            return CalcResult();
        }

        CalcResult r;
        r.valid = true;
        r.isNumber = false;
        r.pixels = num * factor;
        return r;
    }
};

static QString substituteVarsRecursive(const QString &input, const khtml::RenderStyle *style,
                                       QSet<QString> &visiting, int depth, bool &ok)
{
    if (depth > 32) {
        ok = false;
        return QString();
    }

    QString out;
    out.reserve(input.size());
    const int n = input.size();

    for (int i = 0; i < n; ) {
        QChar ch = input.at(i);

        // Preserve quoted strings verbatim
        if (ch == QLatin1Char('"') || ch == QLatin1Char('\'')) {
            QChar quote = ch;
            int start = i++;
            while (i < n) {
                if (input.at(i) == QLatin1Char('\\') && i + 1 < n) {
                    i += 2;
                    continue;
                }
                if (input.at(i) == quote) {
                    ++i;
                    break;
                }
                ++i;
            }
            out.append(input.mid(start, i - start));
            continue;
        }

        // Skip comments
        if (ch == QLatin1Char('/') && i + 1 < n && input.at(i + 1) == QLatin1Char('*')) {
            i += 2;
            while (i + 1 < n && !(input.at(i) == QLatin1Char('*') && input.at(i + 1) == QLatin1Char('/'))) {
                ++i;
            }
            i = qMin(n, i + 2);
            continue;
        }

        // Check for var(
        if ((ch == QLatin1Char('v') || ch == QLatin1Char('V')) &&
            i + 3 < n &&
            (i == 0 || !isIdentChar(input.at(i - 1))) &&
            (input.at(i + 1) == QLatin1Char('a') || input.at(i + 1) == QLatin1Char('A')) &&
            (input.at(i + 2) == QLatin1Char('r') || input.at(i + 2) == QLatin1Char('R')) &&
            input.at(i + 3) == QLatin1Char('(')) {
            int argStart = i + 4;
            int j = argStart;
            int parenDepth = 1;
            int firstComma = -1;
            while (j < n && parenDepth > 0) {
                QChar cj = input.at(j);
                if (cj == QLatin1Char('"') || cj == QLatin1Char('\'')) {
                    QChar q = cj;
                    ++j;
                    while (j < n) {
                        if (input.at(j) == QLatin1Char('\\') && j + 1 < n) {
                            j += 2;
                            continue;
                        }
                        if (input.at(j) == q) {
                            ++j;
                            break;
                        }
                        ++j;
                    }
                    continue;
                }
                if (cj == QLatin1Char('(')) {
                    ++parenDepth;
                } else if (cj == QLatin1Char(')')) {
                    --parenDepth;
                    if (parenDepth == 0) {
                        break;
                    }
                } else if (cj == QLatin1Char(',') && parenDepth == 1 && firstComma == -1) {
                    firstComma = j;
                }
                ++j;
            }
            if (parenDepth != 0) {
                ok = false;
                return QString();
            }

            QString varName;
            bool hasFallback = (firstComma != -1);
            QString fallback;
            if (hasFallback) {
                varName = input.mid(argStart, firstComma - argStart).trimmed();
                fallback = input.mid(firstComma + 1, j - firstComma - 1).trimmed();
            } else {
                varName = input.mid(argStart, j - argStart).trimmed();
            }

            if (!varName.startsWith(QLatin1String("--")) || varName.size() <= 2) {
                ok = false;
                return QString();
            }

            bool resolved = false;
            QString replacement;
            if (style && style->hasCustomProperty(varName) && !visiting.contains(varName)) {
                QString raw = style->customProperty(varName).trimmed();
                if (raw.compare(QLatin1String("initial"), Qt::CaseInsensitive) != 0) {
                    visiting.insert(varName);
                    bool innerOk = true;
                    replacement = substituteVarsRecursive(raw, style, visiting, depth + 1, innerOk);
                    visiting.remove(varName);
                    if (innerOk) {
                        resolved = true;
                    }
                }
            }

            if (!resolved) {
                if (hasFallback) {
                    bool fbOk = true;
                    replacement = substituteVarsRecursive(fallback, style, visiting, depth + 1, fbOk);
                    if (!fbOk) {
                        ok = false;
                        return QString();
                    }
                } else {
                    ok = false;
                    return QString();
                }
            }

            out.append(replacement);
            i = j + 1;
            continue;
        }

        out.append(ch);
        ++i;
    }

    return out;
}

} // anonymous namespace

bool validateCalcExpression(const QString &text, bool allowLength, bool allowPercent, bool allowNumber)
{
    if (!isCalcFunctionText(text)) {
        return false;
    }
    CalcEvalContext dummy;
    dummy.logicalDpiY = 96;
    dummy.viewportWidth = 1000;
    dummy.viewportHeight = 800;
    CalcParser parser(text, dummy);
    CalcResult r = parser.parseTopLevel();
    if (!r.valid) {
        return false;
    }
    if (r.isNumber) {
        return allowNumber || (allowLength && std::fabs(r.pixels) < 1e-9);
    }
    if (std::fabs(r.percent) > 1e-9 && !allowPercent) {
        return false;
    }
    return allowLength || allowPercent;
}

CalcResult evaluateCalcExpression(const QString &text, const CalcEvalContext &ctx)
{
    CalcParser parser(text, ctx);
    return parser.parseTopLevel();
}

QString substituteCSSVariables(const QString &rawValue, const khtml::RenderStyle *style, bool *ok)
{
    QSet<QString> visiting;
    bool localOk = true;
    QString result = substituteVarsRecursive(rawValue, style, visiting, 0, localOk);
    if (ok) {
        *ok = localOk;
    }
    return result;
}

} // namespace DOM
