#ifndef NEONEXUS_COMPAT_KPARTS_HISTORYPROVIDER_H
#define NEONEXUS_COMPAT_KPARTS_HISTORYPROVIDER_H

#include <QObject>
#include <QSet>
#include <QString>

namespace KParts {

class HistoryProvider : public QObject {
    Q_OBJECT
public:
    explicit HistoryProvider(QObject *parent = nullptr) : QObject(parent) {}
    static HistoryProvider *self() {
        static HistoryProvider s_instance;
        return &s_instance;
    }
    virtual bool contains(const QString &item) const { return m_items.contains(item); }
    virtual void insert(const QString &item) { m_items.insert(item); Q_EMIT inserted(item); }
    virtual void remove(const QString &item) { m_items.remove(item); }
    virtual void clear() { m_items.clear(); Q_EMIT cleared(); }

Q_SIGNALS:
    void cleared();
    void updated(const QStringList &items);
    void inserted(const QString &text);

private:
    QSet<QString> m_items;
};

} // namespace KParts

#endif
