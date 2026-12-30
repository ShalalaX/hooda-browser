#ifndef NEONEXUS_COMPAT_KCURSOR_H
#define NEONEXUS_COMPAT_KCURSOR_H
#include <QWidget>
class KCursor {
public:
    static void setAutoHideCursor(QWidget *, bool, bool = false) {}
};
#endif
