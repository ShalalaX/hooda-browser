#ifndef NEONEXUS_COMPAT_KWINDOWSYSTEM_H
#define NEONEXUS_COMPAT_KWINDOWSYSTEM_H

#include <QWidget>

class KWindowSystem {
public:
    static void activateWindow(WId, long = 0) {}
    static void demandAttention(WId, bool = true) {}
    static void setMainWindow(QWidget *, WId) {}
    static bool compositingActive() { return true; }
    static bool isPlatformX11() { return false; }
    static bool isPlatformWayland() { return false; }
};

#endif
