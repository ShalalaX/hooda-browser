#ifndef NEONEXUS_COMPAT_KIO_GLOBAL_H
#define NEONEXUS_COMPAT_KIO_GLOBAL_H

#include <QMap>
#include <QPixmap>
#include <QString>
#include <QUrl>
#include <QVariant>

namespace KIO {

using filesize_t = quint64;

enum CacheControl {
    CC_CacheOnly,
    CC_Cache,
    CC_Verify,
    CC_Refresh,
    CC_Reload
};

enum LoadType {
    Reload,
    NoReload
};

enum JobFlag {
    DefaultFlags = 0,
    HideProgressInfo = 1,
    Resume = 2,
    Overwrite = 4
};
Q_DECLARE_FLAGS(JobFlags, JobFlag)
Q_DECLARE_OPERATORS_FOR_FLAGS(JobFlags)

enum Error {
    ERR_CANNOT_OPEN_FOR_READING = 101,
    ERR_CANNOT_OPEN_FOR_WRITING = 102,
    ERR_DOES_NOT_EXIST = 111,
    ERR_IS_DIRECTORY = 109,
    ERR_UNKNOWN_HOST = 114,
    ERR_ACCESS_DENIED = 115,
    ERR_COULD_NOT_CONNECT = 123,
    ERR_ABORTED = 124,
    ERR_CONNECTION_BROKEN = 125,
    ERR_SERVER_TIMEOUT = 149,
    ERR_NO_CONTENT = 162,
    ERR_UNKNOWN = 199
};

enum RenameDialog_Result {
    R_RESUME = 6,
    R_OVERWRITE = 4,
    R_RENAME = 1,
    R_SKIP = 2,
    R_CANCEL = 0
};

class MetaData : public QMap<QString, QString> {
public:
    using QMap<QString, QString>::QMap;
    MetaData() = default;
    MetaData(const QMap<QString, QString> &m) : QMap<QString, QString>(m) {}
    MetaData &operator+=(const QMap<QString, QString> &other) {
        for (auto it = other.cbegin(); it != other.cend(); ++it) {
            insert(it.key(), it.value());
        }
        return *this;
    }
    QVariant toVariant() const {
        QVariantMap m;
        for (auto it = cbegin(); it != cend(); ++it) m.insert(it.key(), it.value());
        return m;
    }
};

class UDSEntry {
public:
    enum StandardFieldTypes {
        UDS_NAME = 1,
        UDS_SIZE = 2,
        UDS_MODIFICATION_TIME = 3,
        UDS_MIME_TYPE = 4
    };
    long long numberValue(uint field, long long defaultValue = -1) const {
        return m_nums.value(field, defaultValue);
    }
    QString stringValue(uint field) const {
        return m_strs.value(field);
    }
    bool contains(uint field) const {
        return m_nums.contains(field) || m_strs.contains(field);
    }
private:
    QMap<uint, long long> m_nums;
    QMap<uint, QString> m_strs;
};

inline QString getCacheControlString(CacheControl cc) {
    switch (cc) {
    case CC_CacheOnly: return QStringLiteral("cacheonly");
    case CC_Cache:     return QStringLiteral("cache");
    case CC_Verify:    return QStringLiteral("verify");
    case CC_Refresh:   return QStringLiteral("refresh");
    case CC_Reload:    return QStringLiteral("reload");
    }
    return QStringLiteral("verify");
}

inline QString convertSize(filesize_t size) {
    if (size < 1024) return QString::number(size) + QStringLiteral(" B");
    if (size < 1024 * 1024) return QString::number(size / 1024.0, 'f', 1) + QStringLiteral(" KiB");
    return QString::number(size / (1024.0 * 1024.0), 'f', 1) + QStringLiteral(" MiB");
}

inline QString buildErrorString(int errorCode, const QString &errorText) {
    return errorText.isEmpty() ? QStringLiteral("Network error (%1)").arg(errorCode) : errorText;
}

inline QByteArray rawErrorDetail(int errorCode, const QString &errorText,
                                 const QUrl *reqUrl = nullptr, int = -1) {
    Q_UNUSED(reqUrl);
    return buildErrorString(errorCode, errorText).toUtf8();
}

inline QString iconNameForUrl(const QUrl &) { return QStringLiteral("text-html"); }
inline QPixmap pixmapForUrl(const QUrl &, mode_t = 0, int = 0, int = 16, int = 0, QString * = nullptr) {
    return QPixmap();
}

} // namespace KIO

#endif // NEONEXUS_COMPAT_KIO_GLOBAL_H
