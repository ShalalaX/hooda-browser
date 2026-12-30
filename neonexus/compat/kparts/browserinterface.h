#ifndef NEONEXUS_COMPAT_KPARTS_BROWSERINTERFACE_H
#define NEONEXUS_COMPAT_KPARTS_BROWSERINTERFACE_H

#include <QObject>
#include <QVariant>

namespace KParts {

class BrowserInterface : public QObject {
    Q_OBJECT
public:
    explicit BrowserInterface(QObject *parent = nullptr) : QObject(parent) {}
    void callMethod(const char *, const QVariant &) {}
};

} // namespace KParts

#endif
