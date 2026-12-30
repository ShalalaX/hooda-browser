#ifndef NEONEXUS_COMPAT_KABOUTDATA_H
#define NEONEXUS_COMPAT_KABOUTDATA_H

#include <QString>

namespace KAboutLicense {
enum LicenseKey { Unknown = 0, GPL = 1, GPL_V2 = 2, LGPL = 3, LGPL_V2 = 4 };
}

class KAboutData {
public:
    enum LicenseKey { Unknown = 0, GPL = 1, GPL_V2 = 2, LGPL = 3, LGPL_V2 = 4 };
    KAboutData() = default;
    KAboutData(const QString &componentName, const QString &displayName = QString(),
               const QString &version = QString(), const QString &shortDesc = QString(),
               int = 0, const QString & = QString(), const QString & = QString(),
               const QString & = QString(), const QString & = QString())
        : m_componentName(componentName), m_displayName(displayName), m_version(version), m_shortDesc(shortDesc) {}

    QString componentName() const { return m_componentName; }
    QString displayName() const { return m_displayName; }
    QString version() const { return m_version; }
    KAboutData &addAuthor(const QString &, const QString & = QString(), const QString & = QString(), const QString & = QString()) { return *this; }
    KAboutData &addCredit(const QString &, const QString & = QString(), const QString & = QString(), const QString & = QString()) { return *this; }
    static KAboutData applicationData() { return KAboutData(QStringLiteral("neonexus"), QStringLiteral("Neo Nexus"), QStringLiteral("0.1.0")); }

private:
    QString m_componentName;
    QString m_displayName;
    QString m_version;
    QString m_shortDesc;
};

#endif
