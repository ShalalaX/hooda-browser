#ifndef NEONEXUS_COMPAT_KIO_JOBCLASSES_H
#define NEONEXUS_COMPAT_KIO_JOBCLASSES_H

#include "../kjob.h"
#include "global.h"

#include <QByteArray>
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QStringList>
#include <QUrl>

class QNetworkReply;

namespace KIO {

struct SslHostInfo {
    bool valid = false;
    QString host;
    QString protocol;
    QString cipher;
    QString subjectCN;
    QString subjectOrg;
    QString issuerCN;
    QString issuerOrg;
    QDateTime effectiveDate;
    QDateTime expiryDate;
    QString sha256Fingerprint;
    QStringList sanDomains;
};

class JobUiDelegate : public KJobUiDelegate {
    Q_OBJECT
public:
    explicit JobUiDelegate(QObject *parent = nullptr) : KJobUiDelegate(parent) {}
};

class Job : public KJob {
    Q_OBJECT
public:
    explicit Job(QObject *parent = nullptr) : KJob(parent) {
        setUiDelegate(new JobUiDelegate(this));
    }
    ~Job() override = default;

    void addMetaData(const QString &key, const QString &value) { m_outgoingMetaData.insert(key, value); }
    void addMetaData(const QMap<QString, QString> &values) { m_outgoingMetaData += values; }
    void mergeMetaData(const QMap<QString, QString> &values) {
        for (auto it = values.cbegin(); it != values.cend(); ++it) {
            if (!m_outgoingMetaData.contains(it.key())) m_outgoingMetaData.insert(it.key(), it.value());
        }
    }
    QString queryMetaData(const QString &key) const { return m_incomingMetaData.value(key); }
    MetaData metaData() const { return m_incomingMetaData; }
    MetaData outgoingMetaData() const { return m_outgoingMetaData; }
    QStringList detailedErrorStrings(const QUrl * = nullptr, int = -1) const {
        return { errorText() };
    }
    JobUiDelegate *ui() const { return static_cast<JobUiDelegate *>(uiDelegate()); }

protected:
    MetaData m_outgoingMetaData;
    MetaData m_incomingMetaData;
};

class SimpleJob : public Job {
    Q_OBJECT
public:
    explicit SimpleJob(const QUrl &url, QObject *parent = nullptr) : Job(parent), m_url(url) {}
    const QUrl &url() const { return m_url; }
    void putOnHold() {}
    static void removeOnHold() {}

protected:
    QUrl m_url;
};

class StatJob : public SimpleJob {
    Q_OBJECT
public:
    explicit StatJob(const QUrl &url, QObject *parent = nullptr) : SimpleJob(url, parent) {}
    const UDSEntry &statResult() const { return m_entry; }
    void setSide(bool) {}
    void setDetails(short) {}
protected:
    UDSEntry m_entry;
};

class TransferJob : public SimpleJob {
    Q_OBJECT
public:
    explicit TransferJob(const QUrl &url, const QByteArray &postData = QByteArray(),
                         bool isPost = false, QObject *parent = nullptr);
    ~TransferJob() override;

    bool isErrorPage() const { return m_isErrorPage; }
    QString mimetype() const { return m_mimetype; }
    QUrl redirectUrl() const { return m_redirectUrl; }
    void setModificationTime(const QDateTime &) {}
    void setAsyncDataEnabled(bool) {}
    void sendAsyncData(const QByteArray &) {}
    void setTotalSize(filesize_t bytes) { setTotalAmount(Bytes, bytes); }
    bool kill(KillVerbosity verbosity = Quietly) override;
    bool suspend() override;
    bool resume() override;

    void setNetworkManager(QNetworkAccessManager *nam);

    static QNetworkAccessManager *networkManager();
    static QNetworkAccessManager *createPrivateNetworkManager(QObject *parent = nullptr);
    static void registerPrivateWindow(quintptr winId, QNetworkAccessManager *nam);
    static void unregisterPrivateWindow(quintptr winId);
    static QNetworkAccessManager *networkManagerForWindow(quintptr winId);
    static SslHostInfo sslInfoForHost(const QString &host);

Q_SIGNALS:
    void data(KIO::Job *job, const QByteArray &data);
    void dataReq(KIO::Job *job, QByteArray &data);
    void redirection(KIO::Job *job, const QUrl &url);
    void permanentRedirection(KIO::Job *job, const QUrl &fromUrl, const QUrl &toUrl);
    void mimetype(KIO::Job *job, const QString &type);
    void canResume(KIO::Job *job, KIO::filesize_t offset);

protected:
    void beginRequest();
    void handleMetaDataChanged();
    void handleReadyRead();
    void handleFinished();

    QByteArray m_postData;
    bool m_isPost = false;
    bool m_isErrorPage = false;
    bool m_mimetypeEmitted = false;
    QString m_mimetype;
    QUrl m_redirectUrl;
    QPointer<QNetworkAccessManager> m_customNam;
    QPointer<QNetworkReply> m_reply;
};

class StoredTransferJob : public TransferJob {
    Q_OBJECT
public:
    explicit StoredTransferJob(const QUrl &url, const QByteArray &postData = QByteArray(),
                               bool isPost = false, QObject *parent = nullptr);
    QByteArray data() const { return m_storedData; }
    void setData(const QByteArray &arr) { m_storedData = arr; }

private:
    QByteArray m_storedData;
};

class FileCopyJob : public Job {
    Q_OBJECT
public:
    FileCopyJob(const QUrl &src, const QUrl &dest, QObject *parent = nullptr)
        : Job(parent), m_src(src), m_dest(dest) {}
    QUrl srcUrl() const { return m_src; }
    QUrl destUrl() const { return m_dest; }
private:
    QUrl m_src;
    QUrl m_dest;
};

namespace Scheduler {
inline void setJobPriority(SimpleJob *, int) {}
inline void checkSlaveOnHold(bool) {}
} // namespace Scheduler

namespace HostInfo {
inline void prefetchHost(const QString &) {}
inline void setCacheSize(int) {}
inline void setTTL(int) {}
} // namespace HostInfo

} // namespace KIO

#endif // NEONEXUS_COMPAT_KIO_JOBCLASSES_H
