#ifndef NEONEXUS_COMPAT_KURLAUTHORIZED_H
#define NEONEXUS_COMPAT_KURLAUTHORIZED_H

#include <QString>
#include <QUrl>

namespace KUrlAuthorized {

inline bool isRemoteScheme(const QString &scheme) {
    return scheme == QLatin1String("http") ||
           scheme == QLatin1String("https") ||
           scheme == QLatin1String("ftp") ||
           scheme == QLatin1String("ws") ||
           scheme == QLatin1String("wss");
}

inline bool isLocalResourceScheme(const QString &scheme) {
    return scheme == QLatin1String("file") ||
           scheme == QLatin1String("qrc") ||
           scheme == QLatin1String("smb");
}

inline bool authorizeUrlAction(const QString &action, const QUrl &baseUrl, const QUrl &destUrl) {
    if (!destUrl.isValid()) {
        return false;
    }
    // User-initiated navigation with no base document URL is allowed.
    if (baseUrl.isEmpty() || !baseUrl.isValid()) {
        return true;
    }

    const QString act = action.toLower();
    const QString baseScheme = baseUrl.scheme().toLower();
    const QString destScheme = destUrl.scheme().toLower();

    if (act == QLatin1String("redirect") || act == QLatin1String("open") || act == QLatin1String("list")) {
        // KDE/KHTML rule: never allow remote or data: documents to load, redirect to,
        // or link to local filesystem or Qt resource (file:, qrc:, smb:) URLs.
        if ((isRemoteScheme(baseScheme) || baseScheme == QLatin1String("data") ||
             baseScheme == QLatin1String("javascript")) &&
            isLocalResourceScheme(destScheme)) {
            return false;
        }
        // Built-in about: pages (about:hooda, about:private) may load qrc:/ brand assets,
        // but must not access arbitrary local file:// paths.
        if (baseScheme == QLatin1String("about") && destScheme == QLatin1String("file")) {
            return false;
        }
    }
    return true;
}

inline bool authorize(const QString &) { return true; }

} // namespace KUrlAuthorized

#endif
