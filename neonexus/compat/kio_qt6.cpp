#include "kio/jobclasses.h"
#include <ExtensionManager.h>

#include <cstdio>
#include <QCryptographicHash>
#include <QFile>
#include <QHash>
#include <QMimeDatabase>
#include <QNetworkAccessManager>
#include <QNetworkCookieJar>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSslCertificate>
#include <QSslCipher>
#include <QSslConfiguration>
#include <QTimer>

namespace KIO {

static QHash<QString, SslHostInfo> &sslHostCache() {
    static QHash<QString, SslHostInfo> s_cache;
    return s_cache;
}

static void recordSslFromReply(QNetworkReply *reply) {
    if (!reply) return;
    const QUrl u = reply->url();
    if (u.scheme().compare(QLatin1String("https"), Qt::CaseInsensitive) != 0) return;
    const QSslConfiguration cfg = reply->sslConfiguration();
    const QSslCertificate cert = cfg.peerCertificate();
    if (cert.isNull()) return;

    SslHostInfo info;
    info.valid = true;
    info.host = u.host().toLower();
    const QSslCipher cipher = cfg.sessionCipher();
    info.protocol = cipher.isNull() ? QStringLiteral("TLS") : cipher.protocolString();
    info.cipher = cipher.isNull() ? QString() : cipher.name();
    info.subjectCN = cert.subjectInfo(QSslCertificate::CommonName).join(QStringLiteral(", "));
    info.subjectOrg = cert.subjectInfo(QSslCertificate::Organization).join(QStringLiteral(", "));
    info.issuerCN = cert.issuerInfo(QSslCertificate::CommonName).join(QStringLiteral(", "));
    info.issuerOrg = cert.issuerInfo(QSslCertificate::Organization).join(QStringLiteral(", "));
    info.effectiveDate = cert.effectiveDate();
    info.expiryDate = cert.expiryDate();

    const QByteArray digest = cert.digest(QCryptographicHash::Sha256).toHex().toUpper();
    QString fp;
    for (int i = 0; i < digest.size(); i += 2) {
        if (i > 0) fp += QLatin1Char(':');
        fp += QLatin1String(digest.mid(i, 2));
    }
    info.sha256Fingerprint = fp;

    const auto altNames = cert.subjectAlternativeNames();
    for (auto it = altNames.cbegin(); it != altNames.cend(); ++it) {
        if (it.key() == QSsl::DnsEntry && info.sanDomains.size() < 8) {
            info.sanDomains.append(it.value());
        }
    }
    sslHostCache().insert(info.host, info);
}

SslHostInfo TransferJob::sslInfoForHost(const QString &host) {
    return sslHostCache().value(host.trimmed().toLower());
}

static QHash<quintptr, QPointer<QNetworkAccessManager>> &privateWindowManagers() {
    static QHash<quintptr, QPointer<QNetworkAccessManager>> s_map;
    return s_map;
}

QNetworkAccessManager *TransferJob::networkManager() {
    static QNetworkAccessManager *s_nam = nullptr;
    if (!s_nam) {
        s_nam = new QNetworkAccessManager();
        s_nam->setStrictTransportSecurityEnabled(true);
    }
    return s_nam;
}

QNetworkAccessManager *TransferJob::createPrivateNetworkManager(QObject *parent) {
    auto *nam = new QNetworkAccessManager(parent);
    nam->setCookieJar(new QNetworkCookieJar(nam));
    nam->setStrictTransportSecurityEnabled(true);
    return nam;
}

void TransferJob::registerPrivateWindow(quintptr winId, QNetworkAccessManager *nam) {
    if (winId != 0 && nam) {
        privateWindowManagers().insert(winId, nam);
    }
}

void TransferJob::unregisterPrivateWindow(quintptr winId) {
    if (winId != 0) {
        privateWindowManagers().remove(winId);
    }
}

QNetworkAccessManager *TransferJob::networkManagerForWindow(quintptr winId) {
    if (winId != 0) {
        auto it = privateWindowManagers().constFind(winId);
        if (it != privateWindowManagers().cend() && !it.value().isNull()) {
            return it.value().data();
        }
    }
    return networkManager();
}

void TransferJob::setNetworkManager(QNetworkAccessManager *nam) {
    m_customNam = nam;
}

TransferJob::TransferJob(const QUrl &url, const QByteArray &postData, bool isPost, QObject *parent)
    : SimpleJob(url, parent), m_postData(postData), m_isPost(isPost) {
    // Defer network dispatch to next event loop tick so callers can connect signals & set metadata first
    QTimer::singleShot(0, this, [this]() { beginRequest(); });
}

TransferJob::~TransferJob() {
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
}

void TransferJob::beginRequest() {
    if (m_url.scheme() == QLatin1String("qrc")) {
        const QString resPath = QStringLiteral(":") + m_url.path();
        QFile f(resPath);
        if (!f.open(QIODevice::ReadOnly)) {
            setError(ERR_CANNOT_OPEN_FOR_READING);
            setErrorText(QStringLiteral("Could not open resource: %1").arg(resPath));
            emitResult();
            return;
        }
        QMimeDatabase db;
        m_mimetype = db.mimeTypeForFile(resPath, QMimeDatabase::MatchExtension).name();
        if (m_mimetype.isEmpty()) m_mimetype = QStringLiteral("application/octet-stream");
        m_incomingMetaData.insert(QStringLiteral("content-type"), m_mimetype);
        m_mimetypeEmitted = true;
        Q_EMIT mimetype(this, m_mimetype);

        const QByteArray bytes = f.readAll();
        setTotalAmount(Bytes, bytes.size());
        setProcessedAmount(Bytes, bytes.size());
        if (!bytes.isEmpty()) {
            Q_EMIT data(this, bytes);
        }
        emitResult();
        return;
    }

    if (m_url.scheme() == QLatin1String("data")) {
        const QString raw = m_url.toString(QUrl::FullyEncoded);
        const int comma = raw.indexOf(QLatin1Char(','));
        if (comma > 5) {
            const QString meta = raw.mid(5, comma - 5);
            const bool isBase64 = meta.endsWith(QLatin1String(";base64"), Qt::CaseInsensitive);
            QString mime = isBase64 ? meta.left(meta.length() - 7) : meta;
            const int semi = mime.indexOf(QLatin1Char(';'));
            if (semi >= 0) mime = mime.left(semi);
            if (mime.isEmpty()) mime = QStringLiteral("text/plain");

            const QByteArray payload = raw.mid(comma + 1).toLatin1();
            const QByteArray bytes = isBase64 ? QByteArray::fromBase64(payload) : QByteArray::fromPercentEncoding(payload);

            m_mimetype = mime;
            m_incomingMetaData.insert(QStringLiteral("content-type"), m_mimetype);
            m_mimetypeEmitted = true;
            Q_EMIT mimetype(this, m_mimetype);
            setTotalAmount(Bytes, bytes.size());
            setProcessedAmount(Bytes, bytes.size());
            if (!bytes.isEmpty()) {
                Q_EMIT data(this, bytes);
            }
            emitResult();
            return;
        }
    }

    if (m_url.isLocalFile()) {
        QFile f(m_url.toLocalFile());
        if (!f.open(QIODevice::ReadOnly)) {
            setError(ERR_CANNOT_OPEN_FOR_READING);
            setErrorText(QStringLiteral("Could not open local file: %1").arg(m_url.toLocalFile()));
            emitResult();
            return;
        }
        QMimeDatabase db;
        m_mimetype = db.mimeTypeForFile(m_url.toLocalFile()).name();
        if (m_mimetype.isEmpty()) m_mimetype = QStringLiteral("text/html");
        m_incomingMetaData.insert(QStringLiteral("content-type"), m_mimetype);
        m_mimetypeEmitted = true;
        Q_EMIT mimetype(this, m_mimetype);

        QByteArray bytes = f.readAll();
        setTotalAmount(Bytes, bytes.size());
        setProcessedAmount(Bytes, bytes.size());
        if (!bytes.isEmpty()) {
            Q_EMIT data(this, bytes);
        }
        emitResult();
        return;
    }

    // Hooda WebExtensions declarativeNetRequest / ad-block hook
    if (Hooda::ExtensionManager::instance().shouldBlockUrl(m_url)) {
        setError(ERR_ABORTED);
        setErrorText(QStringLiteral("Blocked by Hooda extension"));
        emitResult();
        return;
    }

    QNetworkRequest req(m_url);
    req.setTransferTimeout(15000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Hooda/0.3"));
    req.setRawHeader("Accept", "text/html,application/xhtml+xml,application/xml;q=0.9,image/webp,image/png,image/jpeg,image/gif,*/*;q=0.8");
    req.setRawHeader("Accept-Language", "en-US,en;q=0.9");

    const QString customHeaders = m_outgoingMetaData.value(QStringLiteral("customHTTPHeader"));
    if (!customHeaders.isEmpty()) {
        for (const QString &line : customHeaders.split(QLatin1String("\r\n"), Qt::SkipEmptyParts)) {
            int colon = line.indexOf(QLatin1Char(':'));
            if (colon > 0) {
                req.setRawHeader(line.left(colon).trimmed().toLatin1(),
                                 line.mid(colon + 1).trimmed().toLatin1());
            }
        }
    }
    const QString referrer = m_outgoingMetaData.value(QStringLiteral("referrer"));
    if (!referrer.isEmpty()) {
        req.setRawHeader("Referer", referrer.toLatin1());
    }
    const QString contentType = m_outgoingMetaData.value(QStringLiteral("content-type"));
    if (!contentType.isEmpty()) {
        QString ct = contentType;
        if (ct.startsWith(QLatin1String("Content-Type:"), Qt::CaseInsensitive)) {
            ct = ct.mid(13).trimmed();
        }
        req.setHeader(QNetworkRequest::ContentTypeHeader, ct);
    }

    QNetworkAccessManager *nam = m_customNam ? m_customNam.data() : networkManager();
    if (m_isPost) {
        m_reply = nam->post(req, m_postData);
    } else {
        m_reply = nam->get(req);
    }

    connect(m_reply, &QNetworkReply::redirected, this, [this](const QUrl &url) {
        if (url.isValid() && url != m_url) {
            m_redirectUrl = url;
            m_url = url;
            Q_EMIT redirection(this, url);
        }
    });
    connect(m_reply, &QNetworkReply::encrypted, this, [this]() {
        recordSslFromReply(m_reply);
    });
    connect(m_reply, &QNetworkReply::metaDataChanged, this, &TransferJob::handleMetaDataChanged);
    connect(m_reply, &QNetworkReply::readyRead, this, &TransferJob::handleReadyRead);
    connect(m_reply, &QNetworkReply::finished, this, &TransferJob::handleFinished);
}

void TransferJob::handleMetaDataChanged() {
    if (!m_reply) return;
    recordSslFromReply(m_reply);

    const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    // Ignore intermediate 3xx redirects; wait for final destination response
    if (status >= 300 && status < 400 &&
        m_reply->attribute(QNetworkRequest::RedirectionTargetAttribute).isValid()) {
        return;
    }

    if (status > 0) {
        m_incomingMetaData.insert(QStringLiteral("responsecode"), QString::number(status));
        m_isErrorPage = (status >= 400);
        if (qEnvironmentVariableIsSet("NEONEXUS_DEBUG_NET")) {
            std::printf("NET %d %s (%s)\n", status, m_reply->url().toString().toUtf8().constData(),
                        m_reply->header(QNetworkRequest::ContentTypeHeader).toString().toUtf8().constData());
            std::fflush(stdout);
        }
    }

    const QUrl finalUrl = m_reply->url();
    if (finalUrl.isValid() && finalUrl != m_url) {
        m_redirectUrl = finalUrl;
        m_url = finalUrl;
        Q_EMIT redirection(this, finalUrl);
    }

    QString ct = m_reply->header(QNetworkRequest::ContentTypeHeader).toString();
    if (!ct.isEmpty()) {
        const QStringList parts = ct.split(QLatin1Char(';'));
        m_mimetype = parts.first().trimmed().toLower();
        for (int i = 1; i < parts.size(); ++i) {
            const QString p = parts[i].trimmed();
            if (p.startsWith(QLatin1String("charset="), Qt::CaseInsensitive)) {
                m_incomingMetaData.insert(QStringLiteral("charset"), p.mid(8).trimmed());
            }
        }
    }
    if (m_mimetype.isEmpty()) {
        m_mimetype = QStringLiteral("text/html");
    }

    // Collect HTTP headers
    QString rawHeaders;
    for (const auto &pair : m_reply->rawHeaderPairs()) {
        rawHeaders += QString::fromLatin1(pair.first) + QStringLiteral(": ")
                    + QString::fromLatin1(pair.second) + QLatin1Char('\n');
    }
    if (!rawHeaders.isEmpty()) {
        m_incomingMetaData.insert(QStringLiteral("HTTP-Headers"), rawHeaders);
    }

    if (!m_mimetypeEmitted) {
        m_mimetypeEmitted = true;
        Q_EMIT mimetype(this, m_mimetype);
    }
}

void TransferJob::handleReadyRead() {
    if (!m_reply || !m_reply->isOpen()) return;
    const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status >= 300 && status < 400 &&
        m_reply->attribute(QNetworkRequest::RedirectionTargetAttribute).isValid()) {
        m_reply->readAll();
        return;
    }
    if (!m_mimetypeEmitted) {
        handleMetaDataChanged();
    }
    QByteArray chunk = m_reply->readAll();
    if (!chunk.isEmpty()) {
        m_processed += chunk.size();
        Q_EMIT data(this, chunk);
    }
}

void TransferJob::handleFinished() {
    if (m_reply) {
        handleReadyRead();
        if (m_reply->error() != QNetworkReply::NoError && !m_isErrorPage) {
            if (qEnvironmentVariableIsSet("NEONEXUS_DEBUG_NET")) {
                std::printf("NET ERR %d %s: %s\n", static_cast<int>(m_reply->error()),
                            m_url.toString().toUtf8().constData(), m_reply->errorString().toUtf8().constData());
                std::fflush(stdout);
            }
            setError(ERR_COULD_NOT_CONNECT);
            setErrorText(m_reply->errorString());
        }
        m_reply->disconnect(this);
        m_reply->deleteLater();
        m_reply = nullptr;
    }
    emitResult();
}

bool TransferJob::kill(KillVerbosity verbosity) {
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
    return SimpleJob::kill(verbosity);
}

bool TransferJob::suspend() {
    return SimpleJob::suspend();
}

bool TransferJob::resume() {
    return SimpleJob::resume();
}

StoredTransferJob::StoredTransferJob(const QUrl &url, const QByteArray &postData, bool isPost, QObject *parent)
    : TransferJob(url, postData, isPost, parent) {
    connect(this, &TransferJob::data, this, [this](KIO::Job *, const QByteArray &chunk) {
        m_storedData.append(chunk);
    });
}

} // namespace KIO
