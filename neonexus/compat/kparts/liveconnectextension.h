#ifndef NEONEXUS_COMPAT_KPARTS_LIVECONNECTEXTENSION_H
#define NEONEXUS_COMPAT_KPARTS_LIVECONNECTEXTENSION_H

#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <QStringList>

namespace KParts {

class LiveConnectExtension : public QObject {
    Q_OBJECT
public:
    enum Type { TypeVoid = 0, TypeBool, TypeFunction, TypeNumber, TypeObject, TypeString };
    using ArgList = QList<QPair<Type, QString>>;

    explicit LiveConnectExtension(QObject *parent = nullptr) : QObject(parent) {}
    virtual bool get(const unsigned long, const QString &, Type &, unsigned long &, QString &) { return false; }
    virtual bool put(const unsigned long, const QString &, const QString &) { return false; }
    virtual bool call(const unsigned long, const QString &, const QStringList &, Type &, unsigned long &, QString &) { return false; }
    virtual void unregister(const unsigned long) {}

    static LiveConnectExtension *childObject(QObject *obj) {
        return obj ? obj->findChild<LiveConnectExtension *>(QString(), Qt::FindDirectChildrenOnly) : nullptr;
    }

Q_SIGNALS:
    void partEvent(const unsigned long objid, const QString &event, const KParts::LiveConnectExtension::ArgList &args);
};

} // namespace KParts

#endif
