#ifndef NEONEXUS_COMPAT_KCONFIG_H
#define NEONEXUS_COMPAT_KCONFIG_H

#include "kconfiggroup.h"
#include <QStandardPaths>
#include <QString>
#include <QStringList>

class KConfig {
public:
    enum OpenFlag {
        IncludeGlobals = 0x01,
        CascadeConfig = 0x02,
        SimpleConfig = 0x00,
        NoCascade = IncludeGlobals,
        NoGlobals = CascadeConfig,
        FullConfig = IncludeGlobals | CascadeConfig
    };
    Q_DECLARE_FLAGS(OpenFlags, OpenFlag)

    explicit KConfig(const QString &file = QString(),
                     OpenFlags = FullConfig,
                     QStandardPaths::StandardLocation = QStandardPaths::GenericConfigLocation)
        : m_file(file) {}
    virtual ~KConfig() = default;

    KConfigGroup group(const QString &group) { return KConfigGroup(this, group); }
    KConfigGroup group(const char *group) { return KConfigGroup(this, QString::fromUtf8(group)); }
    const KConfigGroup group(const QString &group) const { return KConfigGroup(this, group); }
    const KConfigGroup group(const char *group) const { return KConfigGroup(this, QString::fromUtf8(group)); }

    bool hasGroup(const QString &) const { return false; }
    bool hasGroup(const char *) const { return false; }
    QStringList groupList() const { return {}; }
    void reparseConfiguration() {}
    bool sync() { return true; }
    QString name() const { return m_file; }

private:
    QString m_file;
};

Q_DECLARE_OPERATORS_FOR_FLAGS(KConfig::OpenFlags)

#endif // NEONEXUS_COMPAT_KCONFIG_H
