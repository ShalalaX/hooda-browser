#ifndef NEONEXUS_COMPAT_KPROTOCOLINFO_H
#define NEONEXUS_COMPAT_KPROTOCOLINFO_H

#include <QString>
#include <QUrl>

class KProtocolInfo {
public:
    static bool isKnownProtocol(const QString &p) {
        return p == QLatin1String("http") || p == QLatin1String("https") || p == QLatin1String("file") || p == QLatin1String("data") || p == QLatin1String("about");
    }
    static bool isKnownProtocol(const QUrl &u) { return isKnownProtocol(u.scheme()); }
    static bool isHelperProtocol(const QString &) { return false; }
    static bool isHelperProtocol(const QUrl &) { return false; }
    static bool isFilterProtocol(const QString &) { return false; }
    static QString defaultMimetype(const QString &) { return QString(); }
    static QString icon(const QString &) { return QString(); }
    static QString protocolClass(const QString &p) {
        if (p == QLatin1String("http") || p == QLatin1String("https")) return QStringLiteral(":internet");
        return QStringLiteral(":local");
    }
};

#endif
