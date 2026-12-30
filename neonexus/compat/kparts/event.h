#ifndef NEONEXUS_COMPAT_KPARTS_EVENT_H
#define NEONEXUS_COMPAT_KPARTS_EVENT_H

#include <QEvent>
#include <QString>

namespace KParts {

class Part;

class Event : public QEvent {
public:
    explicit Event(const char *eventName) : QEvent(QEvent::User), m_name(eventName ? eventName : "") {}
    virtual const char *eventName() const { return m_name.constData(); }
    static bool test(const QEvent *event, const char *name) {
        if (!event || event->type() != QEvent::User) return false;
        const auto *e = dynamic_cast<const Event *>(event);
        return e && e->m_name == name;
    }
private:
    QByteArray m_name;
};

class GUIActivateEvent : public Event {
public:
    explicit GUIActivateEvent(bool activated) : Event("KParts/GUIActivate"), m_activated(activated) {}
    bool activated() const { return m_activated; }
    static bool test(const QEvent *event) { return Event::test(event, "KParts/GUIActivate"); }
private:
    bool m_activated = false;
};

class PartActivateEvent : public Event {
public:
    PartActivateEvent(bool activated, Part *part, QWidget *widget)
        : Event("KParts/PartActivate"), m_activated(activated), m_part(part), m_widget(widget) {}
    bool activated() const { return m_activated; }
    Part *part() const { return m_part; }
    QWidget *widget() const { return m_widget; }
    static bool test(const QEvent *event) { return Event::test(event, "KParts/PartActivate"); }
private:
    bool m_activated = false;
    Part *m_part = nullptr;
    QWidget *m_widget = nullptr;
};

} // namespace KParts

#endif
