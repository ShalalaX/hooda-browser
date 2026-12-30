#ifndef NEONEXUS_COMPAT_KIO_JOB_H
#define NEONEXUS_COMPAT_KIO_JOB_H

#include "jobclasses.h"
#include <QDateTime>
#include <QIODevice>
#include <QTimer>

namespace KIO {

inline TransferJob *get(const QUrl &url, LoadType = NoReload, JobFlags = DefaultFlags) {
    return new TransferJob(url, QByteArray(), false);
}

inline TransferJob *http_post(const QUrl &url, const QByteArray &postData, JobFlags = DefaultFlags) {
    return new TransferJob(url, postData, true);
}

inline TransferJob *http_post(const QUrl &url, QIODevice *device, qint64 = -1, JobFlags = DefaultFlags) {
    QByteArray data = device ? device->readAll() : QByteArray();
    return new TransferJob(url, data, true);
}

inline StoredTransferJob *storedGet(const QUrl &url, LoadType = NoReload, JobFlags = DefaultFlags) {
    return new StoredTransferJob(url, QByteArray(), false);
}

inline StoredTransferJob *storedHttpPost(const QByteArray &arr, const QUrl &url, JobFlags = DefaultFlags) {
    return new StoredTransferJob(url, arr, true);
}

inline StatJob *stat(const QUrl &url, JobFlags = DefaultFlags) {
    auto *j = new StatJob(url);
    QTimer::singleShot(0, j, [j]() { j->kill(KJob::EmitResult); });
    return j;
}

inline FileCopyJob *file_copy(const QUrl &src, const QUrl &dest, int = -1, JobFlags = DefaultFlags) {
    auto *j = new FileCopyJob(src, dest);
    QTimer::singleShot(0, j, [j]() { j->kill(KJob::EmitResult); });
    return j;
}

inline FileCopyJob *file_move(const QUrl &src, const QUrl &dest, int = -1, JobFlags = DefaultFlags) {
    return file_copy(src, dest);
}

inline SimpleJob *http_update_cache(const QUrl &url, bool, const QDateTime &) {
    auto *j = new SimpleJob(url);
    QTimer::singleShot(0, j, [j]() { j->kill(KJob::EmitResult); });
    return j;
}

} // namespace KIO

#endif // NEONEXUS_COMPAT_KIO_JOB_H
