/*
 * Hooda Browser — Modern CSS Value Parsers
 * (CSS Grid tracks/placement, box-shadow, linear/radial-gradient, transform)
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#ifndef HOODA_CSS_MODERN_VALUES_H
#define HOODA_CSS_MODERN_VALUES_H

#include "css/css_calc.h"
#include "rendering/render_style.h"
#include <QString>
#include <QVector>

namespace DOM
{

// Parse CSS color token (#rgb, #rrggbb, #rrggbbaa, rgb(), rgba(), named color, transparent, currentColor)
bool parseModernCSSColor(const QString &token, const khtml::RenderStyle *style, QColor &outColor);

// Parse linear-gradient(...) or radial-gradient(...)
bool parseCSSGradient(const QString &expr, const khtml::RenderStyle *style, khtml::CSSGradientData &outGrad);

// Parse box-shadow value (comma-separated list of shadows, or "none")
bool parseCSSBoxShadow(const QString &raw, const CalcEvalContext &ctx, khtml::BoxShadowData *&outHead);

// Parse transform value (translate/translateX/translateY/scale/scaleX/scaleY/rotate, or "none")
bool parseCSSTransform(const QString &raw, const CalcEvalContext &ctx, QVector<khtml::TransformOp> &outOps);

// Parse grid-template-columns / grid-template-rows track list
bool parseGridTrackList(const QString &raw, const CalcEvalContext &ctx,
                        QVector<khtml::GridTrackSize> &outTracks,
                        bool &outAutoRepeat, bool &outAutoFit, khtml::GridTrackSize &outAutoTrack);

// Parse a single grid track size (grid-auto-columns / grid-auto-rows)
bool parseSingleGridTrack(const QString &token, const CalcEvalContext &ctx, khtml::GridTrackSize &outTrack);

// Parse grid-column / grid-row shorthand or start/end line spec (e.g. "1 / 3", "span 2", "2 / span 2", "1 / -1")
bool parseGridLineShorthand(const QString &raw, int &outStart, int &outEnd, int &outSpan);
bool parseGridLineSingle(const QString &raw, int &outLine, int &outSpan);

} // namespace DOM

#endif // HOODA_CSS_MODERN_VALUES_H
