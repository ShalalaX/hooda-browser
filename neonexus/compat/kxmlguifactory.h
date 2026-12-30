#ifndef NEONEXUS_COMPAT_KXMLGUIFACTORY_H
#define NEONEXUS_COMPAT_KXMLGUIFACTORY_H

#include "kactioncollection.h"
#include <QWidget>
#include <QList>

class KXMLGUIClient;

class KXMLGUIFactory : public QObject {
    Q_OBJECT
public:
    explicit KXMLGUIFactory(QObject *parent = nullptr) : QObject(parent) {}
    void addClient(KXMLGUIClient *) {}
    void removeClient(KXMLGUIClient *) {}
    QWidget *container(const QString &, KXMLGUIClient *, bool = false) { return nullptr; }
    QList<KXMLGUIClient *> clients() const { return {}; }
};

class KXMLGUIClient {
public:
    KXMLGUIClient() : m_actions(new KActionCollection()) {}
    virtual ~KXMLGUIClient() { delete m_actions; }
    KActionCollection *actionCollection() const { return m_actions; }
    KXMLGUIFactory *factory() const { return nullptr; }
    void setXMLFile(const QString &, bool = false, bool = true) {}
    void plugActionList(const QString &, const QList<QAction *> &) {}
    void unplugActionList(const QString &) {}
    void insertChildClient(KXMLGUIClient *) {}
    void removeChildClient(KXMLGUIClient *) {}
    QList<KXMLGUIClient *> childClients() const { return {}; }
    QString componentName() const { return QStringLiteral("neonexus"); }
private:
    KActionCollection *m_actions;
};

#endif
