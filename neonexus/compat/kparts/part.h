#ifndef NEONEXUS_COMPAT_KPARTS_PART_H
#define NEONEXUS_COMPAT_KPARTS_PART_H

#include <QObject>
#include <QPointer>
#include <QString>
#include <QWidget>
#include "../kactioncollection.h"
#include "../kxmlguifactory.h"
#include "../kaboutdata.h"
#include "event.h"

namespace KParts {

class PartManager;

class Part : public QObject, public KXMLGUIClient {
    Q_OBJECT
public:
    explicit Part(QObject *parent = nullptr) : QObject(parent) {}
    ~Part() override = default;

    virtual QWidget *widget() { return m_widget; }
    virtual void setManager(PartManager *manager) { m_manager = manager; }
    PartManager *manager() const { return m_manager; }
    void setAutoDeleteWidget(bool autoDelete) { m_autoDeleteWidget = autoDelete; }
    void setAutoDeletePart(bool autoDelete) { m_autoDeletePart = autoDelete; }
    void setComponentData(const KAboutData &, bool = true) {}
    void setComponentName(const QString &, const QString &) {}
    void loadPlugins() {}

Q_SIGNALS:
    void setWindowCaption(const QString &caption);
    void setStatusBarText(const QString &text);

protected:
    virtual void setWidget(QWidget *widget) { m_widget = widget; }
    virtual void partActivateEvent(PartActivateEvent *) {}
    virtual void guiActivateEvent(GUIActivateEvent *) {}
    void customEvent(QEvent *event) override {
        if (GUIActivateEvent::test(event)) {
            guiActivateEvent(static_cast<GUIActivateEvent *>(event));
        } else if (PartActivateEvent::test(event)) {
            partActivateEvent(static_cast<PartActivateEvent *>(event));
        }
    }

    QPointer<QWidget> m_widget;
    PartManager *m_manager = nullptr;
    bool m_autoDeleteWidget = true;
    bool m_autoDeletePart = true;
};

} // namespace KParts

#endif
