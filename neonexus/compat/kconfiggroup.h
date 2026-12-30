#ifndef NEONEXUS_COMPAT_KCONFIGGROUP_H
#define NEONEXUS_COMPAT_KCONFIGGROUP_H

#include <QColor>
#include <QFont>
#include <QMap>
#include <QSettings>
#include <QSharedPointer>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <memory>

class KConfig;
class KSharedConfig;

class KConfigGroup {
public:
    KConfigGroup() = default;
    KConfigGroup(KConfig *master, const QString &group) : m_config(master), m_group(group) {}
    KConfigGroup(const KConfig *master, const QString &group) : m_config(const_cast<KConfig *>(master)), m_group(group) {}
    KConfigGroup(const QSharedPointer<KSharedConfig> &master, const QString &group)
        : m_config(reinterpret_cast<KConfig *>(master.data())), m_group(group) {}
    KConfigGroup(const KConfigGroup &parent, const QString &group)
        : m_config(parent.m_config), m_group(parent.m_group.isEmpty() ? group : parent.m_group + QLatin1Char('/') + group) {}

    bool isValid() const { return !m_group.isEmpty(); }
    bool exists() const { return false; }
    QString name() const { return m_group; }

    KConfigGroup group(const QString &name) const { return KConfigGroup(*this, name); }
    KConfigGroup group(const char *name) const { return group(QString::fromUtf8(name)); }
    bool hasGroup(const QString &) const { return false; }
    bool hasKey(const QString &key) const { return m_values.contains(key); }
    bool hasKey(const char *key) const { return hasKey(QString::fromUtf8(key)); }

    template <typename T>
    T readEntry(const QString &key, const T &defaultValue) const {
        if (m_values.contains(key)) {
            return m_values.value(key).value<T>();
        }
        return defaultValue;
    }

    template <typename T>
    T readEntry(const char *key, const T &defaultValue) const {
        return readEntry(QString::fromUtf8(key), defaultValue);
    }

    QString readEntry(const QString &key, const char *defaultValue = nullptr) const {
        if (m_values.contains(key)) {
            return m_values.value(key).toString();
        }
        return defaultValue ? QString::fromUtf8(defaultValue) : QString();
    }

    QString readEntry(const char *key, const char *defaultValue = nullptr) const {
        return readEntry(QString::fromUtf8(key), defaultValue);
    }

    QStringList readEntry(const QString &key, const QStringList &defaultValue) const {
        if (m_values.contains(key)) {
            return m_values.value(key).toStringList();
        }
        return defaultValue;
    }

    QStringList readEntry(const char *key, const QStringList &defaultValue) const {
        return readEntry(QString::fromUtf8(key), defaultValue);
    }

    QString readPathEntry(const QString &key, const QString &defaultValue) const {
        return readEntry(key, defaultValue);
    }
    QString readPathEntry(const char *key, const QString &defaultValue) const {
        return readEntry(QString::fromUtf8(key), defaultValue);
    }
    QStringList readXdgListEntry(const QString &key, const QStringList &defaultValue = {}) const {
        return readEntry(key, defaultValue);
    }
    QStringList readXdgListEntry(const char *key, const QStringList &defaultValue = {}) const {
        return readEntry(QString::fromUtf8(key), defaultValue);
    }

    void writeEntry(const QString &key, const char *value) {
        m_values.insert(key, QString::fromUtf8(value ? value : ""));
    }
    void writeEntry(const char *key, const char *value) {
        writeEntry(QString::fromUtf8(key), value);
    }
    template <typename T>
    void writeEntry(const QString &key, const T &value) {
        m_values.insert(key, QVariant::fromValue(value));
    }
    template <typename T>
    void writeEntry(const char *key, const T &value) {
        writeEntry(QString::fromUtf8(key), value);
    }
    void writePathEntry(const QString &key, const QString &value) { writeEntry(key, value); }
    void writePathEntry(const char *key, const QString &value) { writeEntry(QString::fromUtf8(key), value); }
    void deleteEntry(const QString &key) { m_values.remove(key); }
    void deleteEntry(const char *key) { m_values.remove(QString::fromUtf8(key)); }
    void deleteGroup() { m_values.clear(); }
    void sync() {}

    QMap<QString, QString> entryMap() const {
        QMap<QString, QString> out;
        for (auto it = m_values.cbegin(); it != m_values.cend(); ++it) {
            out.insert(it.key(), it.value().toString());
        }
        return out;
    }

    QStringList keyList() const { return m_values.keys(); }
    QStringList groupList() const { return {}; }

private:
    KConfig *m_config = nullptr;
    QString m_group;
    QMap<QString, QVariant> m_values;
};

#endif // NEONEXUS_COMPAT_KCONFIGGROUP_H
