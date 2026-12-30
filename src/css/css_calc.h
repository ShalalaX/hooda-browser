/*
 * Neo Nexus — CSS Custom Properties (var()) and CSS Math Functions (calc/min/max/clamp)
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#ifndef NEONEXUS_CSS_CALC_H
#define NEONEXUS_CSS_CALC_H

#include "misc/khtmllayout.h"
#include <QString>

namespace khtml
{
class RenderStyle;
}

namespace DOM
{

struct CalcEvalContext {
    khtml::RenderStyle *style = nullptr;
    khtml::RenderStyle *rootStyle = nullptr;
    int logicalDpiY = 96;
    int viewportWidth = 0;
    int viewportHeight = 0;
};

struct CalcResult {
    bool valid = false;
    bool isNumber = false;
    double pixels = 0.0;
    double percent = 0.0;

    khtml::Length toLength() const;
    double toPixels(double referenceSize = 0.0) const
    {
        return pixels + (percent / 100.0) * referenceSize;
    }
};

// Returns true if text is a CSS math function: calc(...), min(...), max(...), or clamp(...)
bool isCalcFunctionText(const QString &text);

// Returns true if text contains any var(...) call (ignoring strings/comments)
bool containsVarFunction(const QString &text);

// Syntax- and type-checks a calc()/min()/max()/clamp() expression
bool validateCalcExpression(const QString &text, bool allowLength, bool allowPercent, bool allowNumber);

// Evaluates a calc()/min()/max()/clamp() expression to linear (percent, pixels) or pure number
CalcResult evaluateCalcExpression(const QString &text, const CalcEvalContext &ctx);

// Recursively expands all var(--name, fallback) calls using style's custom properties.
// Sets *ok = false on missing variable (without fallback), syntax error, or cycle.
QString substituteCSSVariables(const QString &rawValue, const khtml::RenderStyle *style, bool *ok = nullptr);

} // namespace DOM

#endif // NEONEXUS_CSS_CALC_H
