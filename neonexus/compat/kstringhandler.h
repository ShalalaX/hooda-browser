#ifndef NEONEXUS_COMPAT_KSTRINGHANDLER_H
#define NEONEXUS_COMPAT_KSTRINGHANDLER_H

#include <QString>
#include <QStringList>

namespace KStringHandler {
inline QString csqueeze(const QString &str, int maxlen = 40) {
    if (str.length() <= maxlen || maxlen < 5) return str;
    int part = (maxlen - 3) / 2;
    return str.left(part) + QStringLiteral("...") + str.right(maxlen - 3 - part);
}
inline QString lsqueeze(const QString &str, int maxlen = 40) {
    if (str.length() <= maxlen || maxlen < 5) return str;
    return QStringLiteral("...") + str.right(maxlen - 3);
}
inline QString rsqueeze(const QString &str, int maxlen = 40) {
    if (str.length() <= maxlen || maxlen < 5) return str;
    return str.left(maxlen - 3) + QStringLiteral("...");
}
inline QString tagUrls(const QString &text) { return text; }
inline QString obscure(const QString &str) { return str; }
inline bool matchFileName(const QString &, const QString &) { return false; }
} // namespace KStringHandler

#endif
