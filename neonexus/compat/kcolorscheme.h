#ifndef NEONEXUS_COMPAT_KCOLORSCHEME_H
#define NEONEXUS_COMPAT_KCOLORSCHEME_H

#include "ksharedconfig.h"
#include <QBrush>
#include <QColor>
#include <QPalette>

class KColorScheme {
public:
    enum ColorSet { View, Window, Button, Selection, Tooltip, Complementary };
    enum BackgroundRole {
        NormalBackground = 0,
        AlternateBackground = 1,
        ActiveBackground = 2,
        LinkBackground = 3,
        VisitedBackground = 4,
        NegativeBackground = 5,
        NeutralBackground = 6,
        PositiveBackground = 7
    };
    enum ForegroundRole {
        NormalText = 0,
        InactiveText = 1,
        ActiveText = 2,
        LinkText = 3,
        VisitedText = 4,
        NegativeText = 5,
        NeutralText = 6,
        PositiveText = 7
    };
    enum DecorationRole { FocusColor, HoverColor };

    explicit KColorScheme(QPalette::ColorGroup = QPalette::Active, ColorSet = View, KSharedConfigPtr = KSharedConfigPtr()) {}

    QBrush background(BackgroundRole role = NormalBackground) const {
        switch (role) {
        case NegativeBackground: return QBrush(QColor(255, 220, 220));
        case PositiveBackground: return QBrush(QColor(220, 255, 220));
        case ActiveBackground:   return QBrush(QColor(220, 235, 255));
        default:                 return QPalette().brush(QPalette::Window);
        }
    }
    QBrush foreground(ForegroundRole role = NormalText) const {
        switch (role) {
        case LinkText:    return QBrush(QColor(0, 0, 238));
        case VisitedText: return QBrush(QColor(85, 26, 139));
        case ActiveText:  return QBrush(QColor(0, 102, 204));
        default:          return QPalette().brush(QPalette::WindowText);
        }
    }
    QBrush decoration(DecorationRole) const { return QPalette().brush(QPalette::Highlight); }

    static int contrast() { return 4; }
    static void adjustBackground(QPalette &pal, BackgroundRole newRole = NormalBackground,
                                 QPalette::ColorRole color = QPalette::Base,
                                 ColorSet set = View, KSharedConfigPtr = KSharedConfigPtr()) {
        KColorScheme cs(QPalette::Active, set);
        pal.setBrush(color, cs.background(newRole));
    }
};

#endif
