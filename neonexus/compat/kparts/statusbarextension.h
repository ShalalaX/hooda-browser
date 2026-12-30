#ifndef NEONEXUS_COMPAT_KPARTS_STATUSBAREXTENSION_H
#define NEONEXUS_COMPAT_KPARTS_STATUSBAREXTENSION_H

#include "part.h"
#include <QStatusBar>

namespace KParts {

class StatusBarExtension : public QObject {
    Q_OBJECT
public:
    explicit StatusBarExtension(Part *parent) : QObject(parent) {}
    void addStatusBarItem(QWidget *, int, bool) {}
    void removeStatusBarItem(QWidget *) {}
    QStatusBar *statusBar() const { return nullptr; }
    void setStatusBar(QStatusBar *) {}
    static StatusBarExtension *childObject(QObject *obj) {
        return obj ? obj->findChild<StatusBarExtension *>(QString(), Qt::FindDirectChildrenOnly) : nullptr;
    }
};

} // namespace KParts

#endif
