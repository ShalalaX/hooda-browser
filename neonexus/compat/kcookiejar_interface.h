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

    static QString findDOMCookiesForManager(QNetworkAccessManager *nam, const QString &url) {
        auto *jar = nam ? nam->cookieJar() : nullptr;
        QStringList out;
        if (jar) {
            for (const QNetworkCookie &c : jar->cookiesForUrl(QUrl(url))) {
                if (!c.isHttpOnly()) {
                    out.append(QString::fromLatin1(c.name()) + QLatin1Char('=') + QString::fromLatin1(c.value()));
                }
            }
        }
        return out.join(QStringLiteral("; "));
    }

    static void addCookiesForManager(QNetworkAccessManager *nam, const QString &url, const QByteArray &header) {
        QByteArray raw = header;
        if (raw.startsWith("Set-Cookie:")) raw = raw.mid(11).trimmed();
        auto *jar = nam ? nam->cookieJar() : nullptr;
        if (jar) {
            jar->setCookiesFromUrl(QNetworkCookie::parseCookies(raw), QUrl(url));
        }
    }

    QDBusReply<QString> findDOMCookies(const QString &url, qlonglong winId = 0) {
        auto *nam = KIO::TransferJob::networkManagerForWindow(static_cast<quintptr>(winId));
        return QDBusReply<QString>(findDOMCookiesForManager(nam, url));
    }

    QDBusMessage call(QDBus::CallMode, const QString &method, const QString &url, const QByteArray &header, qlonglong winId = 0) {
        if (method == QLatin1String("addCookies")) {
            auto *nam = KIO::TransferJob::networkManagerForWindow(static_cast<quintptr>(winId));
            addCookiesForManager(nam, url, header);
        }
        return {};
    }
};

} // namespace kde
} // namespace org

#endif
