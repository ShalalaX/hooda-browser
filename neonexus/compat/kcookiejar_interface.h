#ifndef NEONEXUS_COMPAT_KCOOKIEJAR_INTERFACE_H
#define NEONEXUS_COMPAT_KCOOKIEJAR_INTERFACE_H

#include "QDBusConnection"
#include "kio/jobclasses.h"
#include <QNetworkAccessManager>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QUrl>

namespace org {
namespace kde {

class KCookieServer : public QDBusInterface {
public:
    KCookieServer(const QString &service, const QString &path, const QDBusConnection &conn, QObject *parent = nullptr)
        : QDBusInterface(service, path, QString(), conn, parent) {}

    QDBusReply<QString> findDOMCookies(const QString &url, qlonglong = 0) {
        auto *jar = KIO::TransferJob::networkManager()->cookieJar();
        QStringList out;
        if (jar) {
            for (const QNetworkCookie &c : jar->cookiesForUrl(QUrl(url))) {
                if (!c.isHttpOnly()) {
                    out.append(QString::fromLatin1(c.name()) + QLatin1Char('=') + QString::fromLatin1(c.value()));
                }
            }
        }
        return QDBusReply<QString>(out.join(QStringLiteral("; ")));
    }

    QDBusMessage call(QDBus::CallMode, const QString &method, const QString &url, const QByteArray &header, qlonglong = 0) {
        if (method == QLatin1String("addCookies")) {
            QByteArray raw = header;
            if (raw.startsWith("Set-Cookie:")) raw = raw.mid(11).trimmed();
            auto *jar = KIO::TransferJob::networkManager()->cookieJar();
            if (jar) {
                jar->setCookiesFromUrl(QNetworkCookie::parseCookies(raw), QUrl(url));
            }
        }
        return {};
    }
};

} // namespace kde
} // namespace org

#endif
