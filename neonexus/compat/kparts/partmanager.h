#ifndef NEONEXUS_COMPAT_KPARTS_PARTMANAGER_H
#define NEONEXUS_COMPAT_KPARTS_PARTMANAGER_H

#include "part.h"
#include <QList>

namespace KParts {

class PartManager : public QObject {
    Q_OBJECT
public:
    explicit PartManager(QWidget *parent, QObject *parentObj = nullptr) : QObject(parentObj ? parentObj : parent) {}
    explicit PartManager(QObject *parent = nullptr) : QObject(parent) {}
    ~PartManager() override = default;

    virtual void addPart(Part *part, bool setActive = true) {
        if (!m_parts.contains(part)) m_parts.append(part);
        if (setActive) setActivePart(part);
    }
    virtual void removePart(Part *part) {
        m_parts.removeAll(part);
        if (m_activePart == part) m_activePart = nullptr;
    }
    virtual void replacePart(Part *oldPart, Part *newPart, bool setActive = true) {
        removePart(oldPart);
        addPart(newPart, setActive);
    }
    virtual void setActivePart(Part *part, QWidget * = nullptr) {
        m_activePart = part;
        Q_EMIT activePartChanged(part);
    }
    virtual Part *activePart() const { return m_activePart; }
    const QList<Part *> parts() const { return m_parts; }
    void setAllowNestedParts(bool) {}

Q_SIGNALS:
    void partAdded(KParts::Part *part);
    void partRemoved(KParts::Part *part);
    void activePartChanged(KParts::Part *newPart);

private:
    QList<Part *> m_parts;
    Part *m_activePart = nullptr;
};

} // namespace KParts

#endif
