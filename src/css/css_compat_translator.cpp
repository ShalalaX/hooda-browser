/*
 * Hooda Browser — Parse-time Modern CSS Compatibility & Translation Layer
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#include "css/css_compat_translator.h"

#include <QStringList>
#include <QtGlobal>
#include <cmath>

namespace DOM
{

namespace
{

static inline bool isIdentChar(QChar c)
{
    return c.isLetterOrNumber() || c == QLatin1Char('-') || c == QLatin1Char('_') || c.unicode() >= 0x80;
}

static inline int hexDigit(QChar c)
{
    ushort u = c.unicode();
    if (u >= '0' && u <= '9') return u - '0';
    if (u >= 'a' && u <= 'f') return 10 + (u - 'a');
    if (u >= 'A' && u <= 'F') return 10 + (u - 'A');
    return -1;
}

static int skipString(const QString &s, int i)
{
    const int n = s.size();
    QChar quote = s.at(i++);
    while (i < n) {
        if (s.at(i) == QLatin1Char('\\') && i + 1 < n) {
            i += 2;
            continue;
        }
        if (s.at(i) == quote) {
            return i + 1;
        }
        ++i;
    }
    return n;
}

static int skipComment(const QString &s, int i)
{
    const int n = s.size();
    i += 2; // skip /*
    while (i + 1 < n) {
        if (s.at(i) == QLatin1Char('*') && s.at(i + 1) == QLatin1Char('/')) {
            return i + 2;
        }
        ++i;
    }
    return n;
}

static int findMatchingBrace(const QString &s, int openPos, QChar openCh, QChar closeCh)
{
    const int n = s.size();
    int depth = 1;
    int i = openPos + 1;
    while (i < n && depth > 0) {
        QChar c = s.at(i);
        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            i = skipString(s, i);
            continue;
        }
        if (c == QLatin1Char('/') && i + 1 < n && s.at(i + 1) == QLatin1Char('*')) {
            i = skipComment(s, i);
            continue;
        }
        if (c == openCh) {
            ++depth;
        } else if (c == closeCh) {
            --depth;
            if (depth == 0) {
                return i;
            }
        }
        ++i;
    }
    return -1;
}

// Split a CSS declaration value into top-level whitespace-separated tokens (respecting parens/strings)
static QStringList splitTopLevelTokens(const QString &val)
{
    QStringList out;
    const int n = val.size();
    int i = 0;
    while (i < n) {
        while (i < n && val.at(i).isSpace()) ++i;
        if (i >= n) break;
        int start = i;
        int depth = 0;
        while (i < n) {
            QChar c = val.at(i);
            if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
                i = skipString(val, i);
                continue;
            }
            if (c == QLatin1Char('(')) {
                ++depth;
            } else if (c == QLatin1Char(')') && depth > 0) {
                --depth;
            } else if (c.isSpace() && depth == 0) {
                break;
            }
            ++i;
        }
        out.append(val.mid(start, i - start));
    }
    return out;
}

// Translate CSS Color 4 (#rrggbbaa, #rgba, rgb(r g b / a)) and bare viewport units inside a property value
static QString translatePropertyValue(const QString &val)
{
    QString out;
    out.reserve(val.size() + 16);
    const int n = val.size();
    int parenDepth = 0;
    int calcDepth = 0;

    for (int i = 0; i < n; ) {
        QChar c = val.at(i);

        // Preserve strings verbatim
        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            int end = skipString(val, i);
            out.append(val.mid(i, end - i));
            i = end;
            continue;
        }

        // Preserve comments
        if (c == QLatin1Char('/') && i + 1 < n && val.at(i + 1) == QLatin1Char('*')) {
            int end = skipComment(val, i);
            out.append(val.mid(i, end - i));
            i = end;
            continue;
        }

        // Track calc()/min()/max()/clamp() depth so we don't double-wrap viewport units inside calc()
        if (c.isLetter() && (i == 0 || !isIdentChar(val.at(i - 1)))) {
            int j = i;
            while (j < n && isIdentChar(val.at(j))) ++j;
            if (j < n && val.at(j) == QLatin1Char('(')) {
                QString fn = val.mid(i, j - i).toLower();
                if (fn == QLatin1String("url")) {
                    int close = findMatchingBrace(val, j, QLatin1Char('('), QLatin1Char(')'));
                    if (close != -1) {
                        out.append(val.mid(i, close - i + 1));
                        i = close + 1;
                        continue;
                    }
                }
                if (fn == QLatin1String("rgb") || fn == QLatin1String("rgba")) {
                    int close = findMatchingBrace(val, j, QLatin1Char('('), QLatin1Char(')'));
                    if (close != -1) {
                        QString inner = val.mid(j + 1, close - j - 1).trimmed();
                        // Translate CSS Color 4 space-separated rgb(r g b / a) or rgb(r g b)
                        if (!inner.contains(QLatin1Char(',')) && !inner.contains(QLatin1String("var("), Qt::CaseInsensitive)) {
                            int slashIdx = inner.indexOf(QLatin1Char('/'));
                            QString rgbPart = (slashIdx >= 0) ? inner.left(slashIdx).trimmed() : inner;
                            QString alphaPart = (slashIdx >= 0) ? inner.mid(slashIdx + 1).trimmed() : QString();
                            QStringList comps = splitTopLevelTokens(rgbPart);
                            if (comps.size() == 3) {
                                if (!alphaPart.isEmpty()) {
                                    if (alphaPart.endsWith(QLatin1Char('%'))) {
                                        bool ok = false;
                                        double pct = alphaPart.left(alphaPart.size() - 1).toDouble(&ok);
                                        if (ok) alphaPart = QString::number(pct / 100.0, 'g', 4);
                                    }
                                    out.append(QStringLiteral("rgba(%1, %2, %3, %4)")
                                                   .arg(comps[0], comps[1], comps[2], alphaPart));
                                } else {
                                    out.append(QStringLiteral("rgb(%1, %2, %3)")
                                                   .arg(comps[0], comps[1], comps[2]));
                                }
                                i = close + 1;
                                continue;
                            }
                        }
                    }
                }
                if (fn == QLatin1String("calc") || fn == QLatin1String("min") ||
                    fn == QLatin1String("max") || fn == QLatin1String("clamp")) {
                    ++calcDepth;
                    ++parenDepth;
                    out.append(val.mid(i, j - i + 1));
                    i = j + 1;
                    continue;
                }
                if (fn == QLatin1String("var")) {
                    int close = findMatchingBrace(val, j, QLatin1Char('('), QLatin1Char(')'));
                    if (close != -1) {
                        out.append(val.mid(i, close - i + 1));
                        i = close + 1;
                        continue;
                    }
                }
            }
        }

        if (c == QLatin1Char('(')) {
            ++parenDepth;
            out.append(c);
            ++i;
            continue;
        }
        if (c == QLatin1Char(')')) {
            if (calcDepth > 0 && parenDepth == calcDepth) {
                --calcDepth;
            }
            if (parenDepth > 0) --parenDepth;
            out.append(c);
            ++i;
            continue;
        }

        // CSS Color 4: #rrggbbaa (8-digit hex) and #rgba (4-digit hex)
        if (c == QLatin1Char('#')) {
            int j = i + 1;
            while (j < n && hexDigit(val.at(j)) >= 0) ++j;
            int hexLen = j - (i + 1);
            bool boundary = (j >= n || !isIdentChar(val.at(j)));
            if (boundary && hexLen == 8) {
                int r = (hexDigit(val.at(i + 1)) << 4) | hexDigit(val.at(i + 2));
                int g = (hexDigit(val.at(i + 3)) << 4) | hexDigit(val.at(i + 4));
                int b = (hexDigit(val.at(i + 5)) << 4) | hexDigit(val.at(i + 6));
                int a = (hexDigit(val.at(i + 7)) << 4) | hexDigit(val.at(i + 8));
                out.append(QStringLiteral("rgba(%1, %2, %3, %4)")
                               .arg(r).arg(g).arg(b).arg(QString::number(a / 255.0, 'g', 4)));
                i = j;
                continue;
            } else if (boundary && hexLen == 4) {
                int r = hexDigit(val.at(i + 1)) * 17;
                int g = hexDigit(val.at(i + 2)) * 17;
                int b = hexDigit(val.at(i + 3)) * 17;
                int a = hexDigit(val.at(i + 4)) * 17;
                out.append(QStringLiteral("rgba(%1, %2, %3, %4)")
                               .arg(r).arg(g).arg(b).arg(QString::number(a / 255.0, 'g', 4)));
                i = j;
                continue;
            }
        }

        // Bare viewport units outside calc(): e.g. 100vh, 50vw, 100dvh, 100svh, 100lvh, 10vmin, 10vmax
        if (calcDepth == 0 && (c.isDigit() || (c == QLatin1Char('.') && i + 1 < n && val.at(i + 1).isDigit())) &&
            (i == 0 || !isIdentChar(val.at(i - 1)))) {
            int numStart = i;
            int j = i;
            while (j < n && val.at(j).isDigit()) ++j;
            if (j < n && val.at(j) == QLatin1Char('.')) {
                ++j;
                while (j < n && val.at(j).isDigit()) ++j;
            }
            int unitStart = j;
            while (j < n && val.at(j).isLetter()) ++j;
            if (j > unitStart && (j >= n || !isIdentChar(val.at(j)))) {
                QString unit = val.mid(unitStart, j - unitStart).toLower();
                QString mappedUnit;
                if (unit == QLatin1String("vw") || unit == QLatin1String("dvw") ||
                    unit == QLatin1String("svw") || unit == QLatin1String("lvw")) {
                    mappedUnit = QStringLiteral("vw");
                } else if (unit == QLatin1String("vh") || unit == QLatin1String("dvh") ||
                           unit == QLatin1String("svh") || unit == QLatin1String("lvh")) {
                    mappedUnit = QStringLiteral("vh");
                } else if (unit == QLatin1String("vmin") || unit == QLatin1String("dvmin") ||
                           unit == QLatin1String("svmin") || unit == QLatin1String("lvmin")) {
                    mappedUnit = QStringLiteral("vmin");
                } else if (unit == QLatin1String("vmax") || unit == QLatin1String("dvmax") ||
                           unit == QLatin1String("svmax") || unit == QLatin1String("lvmax")) {
                    mappedUnit = QStringLiteral("vmax");
                }
                if (!mappedUnit.isEmpty()) {
                    out.append(QStringLiteral("calc(%1%2)").arg(val.mid(numStart, unitStart - numStart), mappedUnit));
                    i = j;
                    continue;
                }
            }
        }

        out.append(c);
        ++i;
    }

    return out;
}

static QString translateSingleDeclaration(const QString &propRaw, const QString &valRaw)
{
    QString prop = propRaw.trimmed();
    QString val = valRaw.trimmed();
    if (prop.isEmpty()) {
        return QString();
    }

    // Preserve custom properties verbatim (except still keeping comments intact)
    if (prop.startsWith(QLatin1String("--"))) {
        return prop + QLatin1String(": ") + val;
    }

    QString pLower = prop.toLower();

    // Extract !important suffix so expansions preserve priority on every generated longhand
    QString impSuffix;
    int bangIdx = val.lastIndexOf(QLatin1Char('!'));
    if (bangIdx != -1) {
        QString afterBang = val.mid(bangIdx + 1).trimmed();
        if (afterBang.compare(QLatin1String("important"), Qt::CaseInsensitive) == 0) {
            impSuffix = QStringLiteral(" !important");
            val = val.left(bangIdx).trimmed();
        }
    }

    // Translate modern colors and viewport units inside value
    val = translatePropertyValue(val);

    // 1. Vendor prefix normalization (-webkit-, -moz-)
    if (pLower.startsWith(QLatin1String("-webkit-"))) {
        QString unprefixed = pLower.mid(8);
        if (unprefixed == QLatin1String("box-sizing") ||
            unprefixed == QLatin1String("border-radius") ||
            unprefixed == QLatin1String("flex") ||
            unprefixed == QLatin1String("flex-direction") ||
            unprefixed == QLatin1String("flex-wrap") ||
            unprefixed == QLatin1String("flex-flow") ||
            unprefixed == QLatin1String("flex-grow") ||
            unprefixed == QLatin1String("flex-shrink") ||
            unprefixed == QLatin1String("flex-basis") ||
            unprefixed == QLatin1String("justify-content") ||
            unprefixed == QLatin1String("align-items") ||
            unprefixed == QLatin1String("align-self") ||
            unprefixed == QLatin1String("align-content") ||
            unprefixed == QLatin1String("order")) {
            pLower = unprefixed;
        }
    } else if (pLower.startsWith(QLatin1String("-moz-"))) {
        QString unprefixed = pLower.mid(5);
        if (unprefixed == QLatin1String("box-sizing") ||
            unprefixed == QLatin1String("border-radius")) {
            pLower = unprefixed;
        }
    }

    // 2. Vendor-prefixed display values
    if (pLower == QLatin1String("display")) {
        QString vLower = val.toLower();
        if (vLower == QLatin1String("-webkit-flex") || vLower == QLatin1String("-webkit-box") ||
            vLower == QLatin1String("-moz-box") || vLower == QLatin1String("-ms-flexbox")) {
            val = QStringLiteral("flex");
        } else if (vLower == QLatin1String("-webkit-inline-flex") || vLower == QLatin1String("-ms-inline-flexbox")) {
            val = QStringLiteral("inline-flex");
        }
        return pLower + QLatin1String(": ") + val + impSuffix;
    }

    // 3. Logical properties & inset shorthand
    if (pLower == QLatin1String("inset")) {
        QStringList t = splitTopLevelTokens(val);
        if (t.size() == 1) {
            return QStringLiteral("top: %1%2; right: %1%2; bottom: %1%2; left: %1%2").arg(t[0], impSuffix);
        } else if (t.size() == 2) {
            return QStringLiteral("top: %1%3; right: %2%3; bottom: %1%3; left: %2%3").arg(t[0], t[1], impSuffix);
        } else if (t.size() == 3) {
            return QStringLiteral("top: %1%4; right: %2%4; bottom: %3%4; left: %2%4").arg(t[0], t[1], t[2], impSuffix);
        } else if (t.size() == 4) {
            return QStringLiteral("top: %1%5; right: %2%5; bottom: %3%5; left: %4%5").arg(t[0], t[1], t[2], t[3], impSuffix);
        }
    } else if (pLower == QLatin1String("inset-inline")) {
        QStringList t = splitTopLevelTokens(val);
        if (t.size() == 1) return QStringLiteral("left: %1%2; right: %1%2").arg(t[0], impSuffix);
        if (t.size() == 2) return QStringLiteral("left: %1%3; right: %2%3").arg(t[0], t[1], impSuffix);
    } else if (pLower == QLatin1String("inset-block")) {
        QStringList t = splitTopLevelTokens(val);
        if (t.size() == 1) return QStringLiteral("top: %1%2; bottom: %1%2").arg(t[0], impSuffix);
        if (t.size() == 2) return QStringLiteral("top: %1%3; bottom: %2%3").arg(t[0], t[1], impSuffix);
    } else if (pLower == QLatin1String("inset-inline-start")) {
        return QStringLiteral("left: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("inset-inline-end")) {
        return QStringLiteral("right: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("inset-block-start")) {
        return QStringLiteral("top: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("inset-block-end")) {
        return QStringLiteral("bottom: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("margin-inline")) {
        QStringList t = splitTopLevelTokens(val);
        if (t.size() == 1) return QStringLiteral("margin-left: %1%2; margin-right: %1%2").arg(t[0], impSuffix);
        if (t.size() == 2) return QStringLiteral("margin-left: %1%3; margin-right: %2%3").arg(t[0], t[1], impSuffix);
    } else if (pLower == QLatin1String("margin-block")) {
        QStringList t = splitTopLevelTokens(val);
        if (t.size() == 1) return QStringLiteral("margin-top: %1%2; margin-bottom: %1%2").arg(t[0], impSuffix);
        if (t.size() == 2) return QStringLiteral("margin-top: %1%3; margin-bottom: %2%3").arg(t[0], t[1], impSuffix);
    } else if (pLower == QLatin1String("margin-inline-start")) {
        return QStringLiteral("margin-left: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("margin-inline-end")) {
        return QStringLiteral("margin-right: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("margin-block-start")) {
        return QStringLiteral("margin-top: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("margin-block-end")) {
        return QStringLiteral("margin-bottom: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("padding-inline")) {
        QStringList t = splitTopLevelTokens(val);
        if (t.size() == 1) return QStringLiteral("padding-left: %1%2; padding-right: %1%2").arg(t[0], impSuffix);
        if (t.size() == 2) return QStringLiteral("padding-left: %1%3; padding-right: %2%3").arg(t[0], t[1], impSuffix);
    } else if (pLower == QLatin1String("padding-block")) {
        QStringList t = splitTopLevelTokens(val);
        if (t.size() == 1) return QStringLiteral("padding-top: %1%2; padding-bottom: %1%2").arg(t[0], impSuffix);
        if (t.size() == 2) return QStringLiteral("padding-top: %1%3; padding-bottom: %2%3").arg(t[0], t[1], impSuffix);
    } else if (pLower == QLatin1String("padding-inline-start")) {
        return QStringLiteral("padding-left: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("padding-inline-end")) {
        return QStringLiteral("padding-right: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("padding-block-start")) {
        return QStringLiteral("padding-top: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("padding-block-end")) {
        return QStringLiteral("padding-bottom: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("inline-size")) {
        return QStringLiteral("width: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("min-inline-size")) {
        return QStringLiteral("min-width: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("max-inline-size")) {
        return QStringLiteral("max-width: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("block-size")) {
        return QStringLiteral("height: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("min-block-size")) {
        return QStringLiteral("min-height: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("max-block-size")) {
        return QStringLiteral("max-height: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("border-inline-start")) {
        return QStringLiteral("border-left: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("border-inline-end")) {
        return QStringLiteral("border-right: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("border-block-start")) {
        return QStringLiteral("border-top: %1%2").arg(val, impSuffix);
    } else if (pLower == QLatin1String("border-block-end")) {
        return QStringLiteral("border-bottom: %1%2").arg(val, impSuffix);
    }

    return pLower + QLatin1String(": ") + val + impSuffix;
}

static QString translateDeclBlockBody(const QString &body)
{
    QString out;
    out.reserve(body.size() + 32);
    const int n = body.size();
    int i = 0;

    while (i < n) {
        // Skip whitespace and stray semicolons
        while (i < n && (body.at(i).isSpace() || body.at(i) == QLatin1Char(';'))) ++i;
        if (i >= n) break;

        // Skip comments
        if (body.at(i) == QLatin1Char('/') && i + 1 < n && body.at(i + 1) == QLatin1Char('*')) {
            i = skipComment(body, i);
            continue;
        }

        // Scan declaration up to top-level ';'
        int declStart = i;
        int colonPos = -1;
        int parenDepth = 0, bracketDepth = 0, braceDepth = 0;
        while (i < n) {
            QChar c = body.at(i);
            if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
                i = skipString(body, i);
                continue;
            }
            if (c == QLatin1Char('/') && i + 1 < n && body.at(i + 1) == QLatin1Char('*')) {
                i = skipComment(body, i);
                continue;
            }
            if (c == QLatin1Char('(')) ++parenDepth;
            else if (c == QLatin1Char(')') && parenDepth > 0) --parenDepth;
            else if (c == QLatin1Char('[')) ++bracketDepth;
            else if (c == QLatin1Char(']') && bracketDepth > 0) --bracketDepth;
            else if (c == QLatin1Char('{')) ++braceDepth;
            else if (c == QLatin1Char('}') && braceDepth > 0) --braceDepth;
            else if (c == QLatin1Char(':') && colonPos == -1 && parenDepth == 0 && bracketDepth == 0 && braceDepth == 0) {
                colonPos = i;
            } else if (c == QLatin1Char(';') && parenDepth == 0 && bracketDepth == 0 && braceDepth == 0) {
                break;
            }
            ++i;
        }

        if (colonPos > declStart) {
            QString prop = body.mid(declStart, colonPos - declStart);
            QString val = body.mid(colonPos + 1, i - colonPos - 1);
            QString translated = translateSingleDeclaration(prop, val);
            if (!translated.isEmpty()) {
                out.append(translated);
                out.append(QLatin1String("; "));
            }
        }
        if (i < n && body.at(i) == QLatin1Char(';')) {
            ++i;
        }
    }

    return out;
}

// Simplify simple :where(x) / :is(x) in selector prelude so KHTML CSS2 selector parser accepts them
static QString simplifySelectorPrelude(const QString &sel)
{
    if (!sel.contains(QLatin1String(":where("), Qt::CaseInsensitive) &&
        !sel.contains(QLatin1String(":is("), Qt::CaseInsensitive)) {
        return sel;
    }
    QString out;
    out.reserve(sel.size());
    const int n = sel.size();
    for (int i = 0; i < n; ) {
        QChar c = sel.at(i);
        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            int end = skipString(sel, i);
            out.append(sel.mid(i, end - i));
            i = end;
            continue;
        }
        if (c == QLatin1Char(':')) {
            bool isWhere = (i + 7 <= n && sel.mid(i, 7).compare(QLatin1String(":where("), Qt::CaseInsensitive) == 0);
            bool isIs = (!isWhere && i + 4 <= n && sel.mid(i, 4).compare(QLatin1String(":is("), Qt::CaseInsensitive) == 0);
            if (isWhere || isIs) {
                int openPos = isWhere ? (i + 6) : (i + 3);
                int closePos = findMatchingBrace(sel, openPos, QLatin1Char('('), QLatin1Char(')'));
                if (closePos != -1) {
                    QString inner = sel.mid(openPos + 1, closePos - openPos - 1).trimmed();
                    // If single selector (no comma), unwrap directly
                    if (!inner.contains(QLatin1Char(','))) {
                        out.append(simplifySelectorPrelude(inner));
                        i = closePos + 1;
                        continue;
                    }
                    // If comma list at top of selector, take first simple branch as safe fallback
                    int firstComma = inner.indexOf(QLatin1Char(','));
                    if (firstComma > 0) {
                        out.append(simplifySelectorPrelude(inner.left(firstComma).trimmed()));
                        i = closePos + 1;
                        continue;
                    }
                }
            }
        }
        out.append(c);
        ++i;
    }
    return out;
}

static bool evaluateSupportsCondition(const QString &cond)
{
    QString c = cond.trimmed().toLower();
    // Drop IE/legacy-only @supports hacks
    if (c.contains(QLatin1String("-ms-ime-align")) || c.contains(QLatin1String("-moz-appearance"))) {
        return false;
    }
    // If `@supports not (display: flex)` or `@supports not (--a: 0)` -> false (we DO support these!)
    if (c.startsWith(QLatin1String("not")) && (c.contains(QLatin1String("display: flex")) ||
                                               c.contains(QLatin1String("display:flex")) ||
                                               c.contains(QLatin1String("--")))) {
        return false;
    }
    return true;
}

static QString translateSheetRecursive(const QString &css, int depth)
{
    if (depth > 8) {
        return css;
    }

    QString out;
    out.reserve(css.size() + 64);
    const int n = css.size();
    int i = 0;

    while (i < n) {
        // Skip whitespace
        int wsStart = i;
        while (i < n && css.at(i).isSpace()) ++i;
        if (i > wsStart) {
            out.append(QLatin1Char(' '));
        }
        if (i >= n) break;

        // Skip comments
        if (css.at(i) == QLatin1Char('/') && i + 1 < n && css.at(i + 1) == QLatin1Char('*')) {
            i = skipComment(css, i);
            continue;
        }

        // At-rule
        if (css.at(i) == QLatin1Char('@')) {
            int atStart = i;
            int nameStart = i + 1;
            int j = nameStart;
            while (j < n && isIdentChar(css.at(j))) ++j;
            QString atName = css.mid(nameStart, j - nameStart).toLower();

            // Scan prelude until '{' or ';'
            int preludeStart = j;
            while (j < n) {
                QChar ch = css.at(j);
                if (ch == QLatin1Char('"') || ch == QLatin1Char('\'')) {
                    j = skipString(css, j);
                    continue;
                }
                if (ch == QLatin1Char('/') && j + 1 < n && css.at(j + 1) == QLatin1Char('*')) {
                    j = skipComment(css, j);
                    continue;
                }
                if (ch == QLatin1Char('{') || ch == QLatin1Char(';')) {
                    break;
                }
                ++j;
            }

            if (j < n && css.at(j) == QLatin1Char(';')) {
                // Statement at-rule (@import, @charset, @namespace, @layer a, b;)
                if (atName != QLatin1String("layer")) {
                    out.append(css.mid(atStart, j - atStart + 1));
                }
                i = j + 1;
                continue;
            }

            if (j < n && css.at(j) == QLatin1Char('{')) {
                int close = findMatchingBrace(css, j, QLatin1Char('{'), QLatin1Char('}'));
                if (close == -1) {
                    out.append(css.mid(atStart));
                    break;
                }
                QString prelude = css.mid(preludeStart, j - preludeStart);
                QString inner = css.mid(j + 1, close - j - 1);

                if (atName == QLatin1String("layer")) {
                    // Unwrap @layer block so KHTML parses all rules inside it!
                    out.append(translateSheetRecursive(inner, depth + 1));
                } else if (atName == QLatin1String("supports")) {
                    if (evaluateSupportsCondition(prelude)) {
                        out.append(translateSheetRecursive(inner, depth + 1));
                    }
                } else if (atName == QLatin1String("media")) {
                    out.append(QLatin1String("@media"));
                    out.append(prelude);
                    out.append(QLatin1String("{ "));
                    out.append(translateSheetRecursive(inner, depth + 1));
                    out.append(QLatin1String(" }"));
                } else if (atName == QLatin1String("font-face") || atName == QLatin1String("page")) {
                    out.append(css.mid(atStart, close - atStart + 1));
                } else {
                    // Unknown at-rule (e.g. @keyframes, @container, @property): keep or skip safely
                    if (atName == QLatin1String("container")) {
                        out.append(translateSheetRecursive(inner, depth + 1));
                    }
                }
                i = close + 1;
                continue;
            }

            // Unterminated at-rule
            out.append(css.mid(atStart));
            break;
        }

        // Standard style rule: selector { declarations }
        int selStart = i;
        int j = i;
        while (j < n) {
            QChar ch = css.at(j);
            if (ch == QLatin1Char('"') || ch == QLatin1Char('\'')) {
                j = skipString(css, j);
                continue;
            }
            if (ch == QLatin1Char('/') && j + 1 < n && css.at(j + 1) == QLatin1Char('*')) {
                j = skipComment(css, j);
                continue;
            }
            if (ch == QLatin1Char('{')) {
                break;
            }
            ++j;
        }

        if (j >= n) {
            out.append(css.mid(selStart));
            break;
        }

        int close = findMatchingBrace(css, j, QLatin1Char('{'), QLatin1Char('}'));
        if (close == -1) {
            out.append(css.mid(selStart));
            break;
        }

        QString selector = simplifySelectorPrelude(css.mid(selStart, j - selStart));
        QString decls = translateDeclBlockBody(css.mid(j + 1, close - j - 1));
        out.append(selector);
        out.append(QLatin1String("{ "));
        out.append(decls);
        out.append(QLatin1String("} "));

        i = close + 1;
    }

    return out;
}

} // anonymous namespace

QString translateModernCSSSheet(const QString &css)
{
    if (css.isEmpty()) {
        return css;
    }
    return translateSheetRecursive(css, 0);
}

QString translateModernCSSDeclarationList(const QString &decls)
{
    if (decls.isEmpty()) {
        return decls;
    }
    return translateDeclBlockBody(decls);
}

} // namespace DOM
