#ifndef NEONEXUS_COMPAT_KACTIONCOLLECTION_H
#define NEONEXUS_COMPAT_KACTIONCOLLECTION_H

#include <QAction>
#include <QMap>
#include <QObject>
#include <QString>
#include <QKeySequence>

class KActionCollection : public QObject {
    Q_OBJECT
public:
    explicit KActionCollection(QObject *parent = nullptr, const QString & = QString()) : QObject(parent) {}

    QAction *addAction(const QString &name, QAction *action) {
        if (action) {
            action->setObjectName(name);
            m_actions.insert(name, action);
        }
        return action;
    }
    QAction *addAction(const QString &name, const QObject *receiver = nullptr, const char *member = nullptr) {
        auto *a = new QAction(this);
        a->setObjectName(name);
        if (receiver && member) {
            QObject::connect(a, SIGNAL(triggered(bool)), receiver, member);
        }
        m_actions.insert(name, a);
        return a;
    }
    QAction *addAction(int stdAction, const QString &name, const QObject *receiver = nullptr, const char *member = nullptr) {
        Q_UNUSED(stdAction);
        return addAction(name, receiver, member);
    }
    QAction *action(const QString &name) const { return m_actions.value(name, nullptr); }
    QList<QAction *> actions() const { return m_actions.values(); }
    void setDefaultShortcut(QAction *a, const QKeySequence &s) { if (a) a->setShortcut(s); }
    void setDefaultShortcuts(QAction *a, const QList<QKeySequence> &s) { if (a) a->setShortcuts(s); }
    void setComponentName(const QString &) {}
    void associateWidget(QWidget *) {}

private:
    QMap<QString, QAction *> m_actions;
};

#endif
