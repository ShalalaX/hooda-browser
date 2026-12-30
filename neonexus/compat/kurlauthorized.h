#ifndef NEONEXUS_COMPAT_KURLAUTHORIZED_H
#define NEONEXUS_COMPAT_KURLAUTHORIZED_H

#include <QString>
#include <QUrl>

namespace KUrlAuthorized {
inline bool authorizeUrlAction(const QString &, const QUrl &, const QUrl &) { return true; }
inline bool authorize(const QString &) { return true; }
} // namespace KUrlAuthorized

#endif
