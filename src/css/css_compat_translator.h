/*
 * Hooda Browser — Parse-time Modern CSS Compatibility & Translation Layer
 *
 * Translates modern Chromium/Gecko/CSS3+ constructs into standard CSS understood
 * natively by Hooda Core (KHTML + Flexbox + var() + calc()), with zero layout-time overhead:
 *   - Unwraps @layer { ... } and @supports (...) { ... } blocks
 *   - Normalizes -webkit- / -moz- vendor prefixes (flex, box-sizing, border-radius)
 *   - Translates CSS Logical Properties (inset, margin-inline/block, padding-inline/block, inline/block-size)
 *   - Translates CSS Color 4 (#rrggbbaa, #rgba, space-separated rgb(r g b / a))
 *   - Wraps bare viewport units (vw, vh, dvh, svh, lvh, vmin, vmax) in calc(...)
 *   - Simplifies :where(...) / :is(...) selectors so CSS2 rule parsing retains modern rules
 *
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */
#ifndef HOODA_CSS_COMPAT_TRANSLATOR_H
#define HOODA_CSS_COMPAT_TRANSLATOR_H

#include <QString>

namespace DOM
{

QString translateModernCSSSheet(const QString &css);
QString translateModernCSSDeclarationList(const QString &decls);

} // namespace DOM

#endif // HOODA_CSS_COMPAT_TRANSLATOR_H
