#ifndef NEONEXUS_COMPAT_KPROTOCOLMANAGER_H
#define NEONEXUS_COMPAT_KPROTOCOLMANAGER_H

#include "kio/global.h"
#include <QString>

class KProtocolManager {
public:
    static QString defaultUserAgent() {
        return QStringLiteral("Mozilla/5.0 (Macintosh; Apple Silicon) NeoNexus/0.1 (KHTML, like Gecko)");
    }
    static QString defaultUserAgent(const QString &) { return defaultUserAgent(); }
    static QString userAgentForHost(const QString &) { return defaultUserAgent(); }
    static QString userAgentForUrl(const QUrl &) { return defaultUserAgent(); }
    static QString acceptLanguagesHeader() { return QStringLiteral("en-US, en;q=0.9"); }
    static bool useCache() { return true; }
    static KIO::CacheControl cacheControl() { return KIO::CC_Verify; }
    static int maxCacheAge() { return 86400; }
    static int maxCacheSize() { return 51200; }
    static bool autoResume() { return false; }
    static bool markPartial() { return false; }
    static QString charsetFor(const QUrl &) { return QStringLiteral("utf-8"); }
    static bool supportsListing(const QUrl &) { return false; }
    static void reparseConfiguration() {}
};

#endif
