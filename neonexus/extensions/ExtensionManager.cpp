#include "ExtensionManager.h"

#include <NexusJSRuntime.h>
#include <ecma/kjs_proxy.h>
#include <khtml_part.h>
#include <kio/jobclasses.h>
#include <dom/dom_doc.h>
#include <dom/dom_element.h>
#include <xml/dom_docimpl.h>
#include <xml/dom_elementimpl.h>
#include <xml/dom_textimpl.h>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrlQuery>
#include <QUuid>

#include <zlib.h>
#include <cstring>

namespace Hooda {

namespace {

static quint16 readLE16(const uchar *p) {
    return static_cast<quint16>(p[0]) | (static_cast<quint16>(p[1]) << 8);
}

static quint32 readLE32(const uchar *p) {
    return static_cast<quint32>(p[0]) |
           (static_cast<quint32>(p[1]) << 8) |
           (static_cast<quint32>(p[2]) << 16) |
           (static_cast<quint32>(p[3]) << 24);
}

static QString sanitizeId(const QString &raw) {
    QString s = raw.trimmed().toLower();
    s.replace(QRegularExpression(QStringLiteral("[^a-z0-9._-]+")), QStringLiteral("-"));
    s.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    if (s.isEmpty()) {
        s = QStringLiteral("ext-") + QUuid::createUuid().toString(QUuid::Id128).left(8);
    }
    return s;
}

static QStringList jsonArrayToStringList(const QJsonValue &v) {
    QStringList out;
    if (v.isArray()) {
        for (const QJsonValue &item : v.toArray()) {
            if (item.isString()) {
                out.append(item.toString());
            }
        }
    } else if (v.isString()) {
        out.append(v.toString());
    }
    return out;
}

static QString pickBestIconPath(const QJsonValue &iconVal) {
    if (iconVal.isString()) {
        return iconVal.toString();
    }
    if (!iconVal.isObject()) {
        return QString();
    }
    const QJsonObject obj = iconVal.toObject();
    int bestSize = -1;
    QString bestPath;
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        if (!it.value().isString()) continue;
        int sz = it.key().toInt();
        // Prefer 32 or 48, otherwise largest available
        if (bestPath.isEmpty() ||
            (sz >= 24 && sz <= 64 && (bestSize < 24 || bestSize > 64)) ||
            (sz > bestSize && (bestSize < 24 || sz <= 64))) {
            bestSize = sz;
            bestPath = it.value().toString();
        }
    }
    return bestPath;
}

static bool copyDirRecursive(const QString &srcDir, const QString &dstDir) {
    QDir src(srcDir);
    if (!src.exists()) return false;
    QDir dst(dstDir);
    if (!dst.exists() && !QDir().mkpath(dstDir)) return false;

    QDirIterator it(srcDir, QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QString rel = src.relativeFilePath(it.filePath());
        const QString target = dst.filePath(rel);
        if (it.fileInfo().isDir()) {
            QDir().mkpath(target);
        } else {
            QDir().mkpath(QFileInfo(target).absolutePath());
            QFile::remove(target);
            if (!QFile::copy(it.filePath(), target)) {
                return false;
            }
        }
    }
    return true;
}

static bool wildcardMatch(const QString &pattern, const QString &text, Qt::CaseSensitivity cs = Qt::CaseSensitive) {
    QString rx = QRegularExpression::escape(pattern);
    rx.replace(QStringLiteral("\\*"), QStringLiteral(".*"));
    QRegularExpression::PatternOptions opts = (cs == Qt::CaseInsensitive)
        ? QRegularExpression::CaseInsensitiveOption
        : QRegularExpression::NoPatternOption;
    QRegularExpression re(QStringLiteral("^") + rx + QStringLiteral("$"), opts);
    return re.match(text).hasMatch();
}

} // namespace

ExtensionManager &ExtensionManager::instance() {
    static ExtensionManager s_instance;
    if (!s_instance.m_loaded) {
        s_instance.loadInstalled();
    }
    return s_instance;
}

ExtensionManager::ExtensionManager(QObject *parent) : QObject(parent) {}

QString ExtensionManager::storageRoot() const {
    if (!m_storageRoot.isEmpty()) {
        return m_storageRoot;
    }
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.hooda");
    }
    return base + QStringLiteral("/extensions");
}

void ExtensionManager::setStorageRoot(const QString &dirPath) {
    m_storageRoot = dirPath;
    m_loaded = false;
    m_extensions.clear();
    m_blockedCount = 0;
    loadInstalled();
}

QString ExtensionManager::registryFilePath() const {
    return storageRoot() + QStringLiteral("/registry.json");
}

QString ExtensionManager::storageFilePath(const QString &extId) const {
    return storageRoot() + QStringLiteral("/storage/") + sanitizeId(extId) + QStringLiteral(".json");
}

void ExtensionManager::loadInstalled() {
    m_loaded = true;
    m_extensions.clear();

    QFile f(registryFilePath());
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isArray()) return;

    for (const QJsonValue &val : doc.array()) {
        if (!val.isObject()) continue;
        const QJsonObject rec = val.toObject();
        const QString rootPath = rec.value(QStringLiteral("rootPath")).toString();
        if (rootPath.isEmpty() || !QDir(rootPath).exists()) continue;

        ExtensionInfo info;
        if (!parseManifest(rootPath, info, nullptr)) continue;
        const QString savedId = rec.value(QStringLiteral("id")).toString();
        if (!savedId.isEmpty()) info.id = savedId;
        info.enabled = rec.value(QStringLiteral("enabled")).toBool(true);
        info.unpacked = rec.value(QStringLiteral("unpacked")).toBool(false);
        loadDnrRules(rootPath, info);
        m_extensions.append(info);
    }
}

void ExtensionManager::saveRegistry() {
    QDir().mkpath(storageRoot());
    QJsonArray arr;
    for (const auto &ext : m_extensions) {
        QJsonObject rec;
        rec.insert(QStringLiteral("id"), ext.id);
        rec.insert(QStringLiteral("rootPath"), ext.rootPath);
        rec.insert(QStringLiteral("enabled"), ext.enabled);
        rec.insert(QStringLiteral("unpacked"), ext.unpacked);
        arr.append(rec);
    }
    QFile f(registryFilePath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    }
}

const ExtensionInfo *ExtensionManager::findById(const QString &id) const {
    for (const auto &ext : m_extensions) {
        if (ext.id == id) return &ext;
    }
    return nullptr;
}

bool ExtensionManager::hasPermission(const QString &extId, const QString &permission) const {
    const ExtensionInfo *ext = findById(extId);
    if (!ext || !ext->enabled) return false;
    return ext->permissions.contains(permission, Qt::CaseInsensitive);
}

bool ExtensionManager::parseManifest(const QString &rootDir, ExtensionInfo &outInfo, QString *errOut) const {
    const QString manifestPath = QDir(rootDir).filePath(QStringLiteral("manifest.json"));
    QFile f(manifestPath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
        if (errOut) *errOut = QStringLiteral("manifest.json not found in %1").arg(rootDir);
        return false;
    }
    QJsonParseError perr;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errOut) *errOut = QStringLiteral("Invalid manifest.json: %1").arg(perr.errorString());
        return false;
    }

    const QJsonObject obj = doc.object();
    outInfo = ExtensionInfo();
    outInfo.rawManifest = obj;
    outInfo.rootPath = QDir(rootDir).absolutePath();
    outInfo.manifestVersion = obj.value(QStringLiteral("manifest_version")).toInt(3);
    outInfo.name = obj.value(QStringLiteral("name")).toString().trimmed();
    outInfo.version = obj.value(QStringLiteral("version")).toString(QStringLiteral("1.0.0"));
    outInfo.description = obj.value(QStringLiteral("description")).toString();

    if (outInfo.name.isEmpty()) {
        if (errOut) *errOut = QStringLiteral("manifest.json is missing required 'name' field.");
        return false;
    }

    // Resolve __MSG_...__ localized names/descriptions if present
    auto resolveMsg = [&](const QString &s) -> QString {
        if (!s.startsWith(QLatin1String("__MSG_")) || !s.endsWith(QLatin1String("__"))) return s;
        const QString key = s.mid(6, s.length() - 8);
        const QString locPath = QDir(rootDir).filePath(QStringLiteral("_locales/en/messages.json"));
        QFile lf(locPath);
        if (lf.open(QIODevice::ReadOnly)) {
            const QJsonObject lo = QJsonDocument::fromJson(lf.readAll()).object();
            const QString msg = lo.value(key).toObject().value(QStringLiteral("message")).toString();
            if (!msg.isEmpty()) return msg;
        }
        return s;
    };
    outInfo.name = resolveMsg(outInfo.name);
    outInfo.description = resolveMsg(outInfo.description);

    // Derive deterministic ID from Firefox gecko id or extension name
    QString rawId;
    if (obj.contains(QStringLiteral("browser_specific_settings"))) {
        rawId = obj.value(QStringLiteral("browser_specific_settings")).toObject()
                   .value(QStringLiteral("gecko")).toObject()
                   .value(QStringLiteral("id")).toString();
    } else if (obj.contains(QStringLiteral("applications"))) {
        rawId = obj.value(QStringLiteral("applications")).toObject()
                   .value(QStringLiteral("gecko")).toObject()
                   .value(QStringLiteral("id")).toString();
    }
    if (rawId.isEmpty()) rawId = outInfo.name;
    outInfo.id = sanitizeId(rawId);

    // Permissions (normalize MV2 host patterns inside permissions + MV3 host_permissions)
    outInfo.permissions = jsonArrayToStringList(obj.value(QStringLiteral("permissions")));
    outInfo.hostPermissions = jsonArrayToStringList(obj.value(QStringLiteral("host_permissions")));

    // Normalize MV3 'action' and MV2 'browser_action' / 'page_action'
    QJsonObject actionObj;
    if (obj.contains(QStringLiteral("action")) && obj.value(QStringLiteral("action")).isObject()) {
        actionObj = obj.value(QStringLiteral("action")).toObject();
    } else if (obj.contains(QStringLiteral("browser_action")) && obj.value(QStringLiteral("browser_action")).isObject()) {
        actionObj = obj.value(QStringLiteral("browser_action")).toObject();
    } else if (obj.contains(QStringLiteral("page_action")) && obj.value(QStringLiteral("page_action")).isObject()) {
        actionObj = obj.value(QStringLiteral("page_action")).toObject();
    }
    if (!actionObj.isEmpty()) {
        outInfo.actionTitle = resolveMsg(actionObj.value(QStringLiteral("default_title")).toString(outInfo.name));
        outInfo.actionPopup = actionObj.value(QStringLiteral("default_popup")).toString();
        outInfo.actionIcon = pickBestIconPath(actionObj.value(QStringLiteral("default_icon")));
    }
    if (outInfo.actionTitle.isEmpty()) {
        outInfo.actionTitle = outInfo.name;
    }
    if (outInfo.actionIcon.isEmpty()) {
        outInfo.actionIcon = pickBestIconPath(obj.value(QStringLiteral("icons")));
    }

    // Content scripts (compatible across MV2 & MV3, Chrome & Firefox)
    const QJsonArray csArr = obj.value(QStringLiteral("content_scripts")).toArray();
    for (const QJsonValue &csVal : csArr) {
        if (!csVal.isObject()) continue;
        const QJsonObject cso = csVal.toObject();
        ContentScriptRule rule;
        rule.matches = jsonArrayToStringList(cso.value(QStringLiteral("matches")));
        rule.excludeMatches = jsonArrayToStringList(cso.value(QStringLiteral("exclude_matches")));
        rule.jsFiles = jsonArrayToStringList(cso.value(QStringLiteral("js")));
        rule.cssFiles = jsonArrayToStringList(cso.value(QStringLiteral("css")));
        rule.runAt = cso.value(QStringLiteral("run_at")).toString(QStringLiteral("document_idle"));
        rule.allFrames = cso.value(QStringLiteral("all_frames")).toBool(false);
        if (!rule.matches.isEmpty() && (!rule.jsFiles.isEmpty() || !rule.cssFiles.isEmpty())) {
            outInfo.contentScripts.append(rule);
        }
    }

    // Background scripts (MV2 scripts[] or MV3 service_worker)
    if (obj.contains(QStringLiteral("background")) && obj.value(QStringLiteral("background")).isObject()) {
        const QJsonObject bg = obj.value(QStringLiteral("background")).toObject();
        if (bg.contains(QStringLiteral("service_worker"))) {
            const QString sw = bg.value(QStringLiteral("service_worker")).toString();
            if (!sw.isEmpty()) outInfo.backgroundScripts.append(sw);
        }
        outInfo.backgroundScripts.append(jsonArrayToStringList(bg.value(QStringLiteral("scripts"))));
    }

    return true;
}

void ExtensionManager::loadDnrRules(const QString &rootDir, ExtensionInfo &info) const {
    info.blockRules.clear();
    // Enforce manifest permission before activating network request blocking rules
    const bool hasDnrPerm =
        info.permissions.contains(QStringLiteral("declarativeNetRequest"), Qt::CaseInsensitive) ||
        info.permissions.contains(QStringLiteral("declarativeNetRequestWithHostAccess"), Qt::CaseInsensitive) ||
        info.permissions.contains(QStringLiteral("webRequestBlocking"), Qt::CaseInsensitive);
    if (!hasDnrPerm) {
        return;
    }
    const QJsonObject dnr = info.rawManifest.value(QStringLiteral("declarative_net_request")).toObject();
    const QJsonArray resources = dnr.value(QStringLiteral("rule_resources")).toArray();
    for (const QJsonValue &resVal : resources) {
        if (!resVal.isObject()) continue;
        const QJsonObject ro = resVal.toObject();
        if (!ro.value(QStringLiteral("enabled")).toBool(true)) continue;
        const QString relPath = ro.value(QStringLiteral("path")).toString();
        if (relPath.isEmpty()) continue;

        QFile rf(QDir(rootDir).filePath(relPath));
        if (!rf.open(QIODevice::ReadOnly)) continue;
        const QJsonDocument rdoc = QJsonDocument::fromJson(rf.readAll());
        if (!rdoc.isArray()) continue;

        for (const QJsonValue &rv : rdoc.array()) {
            if (!rv.isObject()) continue;
            const QJsonObject ruleObj = rv.toObject();
            const QJsonObject action = ruleObj.value(QStringLiteral("action")).toObject();
            const QString actionType = action.value(QStringLiteral("type")).toString();
            if (actionType != QLatin1String("block")) continue;

            const QJsonObject cond = ruleObj.value(QStringLiteral("condition")).toObject();
            NetworkBlockRule nbr;
            nbr.id = ruleObj.value(QStringLiteral("id")).toInt(0);
            nbr.actionType = actionType;
            nbr.urlFilter = cond.value(QStringLiteral("urlFilter")).toString();
            nbr.requestDomains = jsonArrayToStringList(cond.value(QStringLiteral("requestDomains")));
            nbr.excludedDomains = jsonArrayToStringList(cond.value(QStringLiteral("excludedRequestDomains")));
            if (!nbr.urlFilter.isEmpty() || !nbr.requestDomains.isEmpty()) {
                info.blockRules.append(nbr);
            }
        }
    }
}

bool ExtensionManager::extractArchiveToDir(const QString &archivePath, const QString &destDir, QString *errOut) {
    static constexpr quint16 kMaxZipEntries = 2048;
    static constexpr qsizetype kMaxArchiveBytes = 64 * 1024 * 1024;       // 64 MiB compressed archive limit
    static constexpr qsizetype kMaxSingleFileBytes = 32 * 1024 * 1024;    // 32 MiB per extracted file
    static constexpr qsizetype kMaxTotalExtractBytes = 128 * 1024 * 1024; // 128 MiB total extracted size

    QFile f(archivePath);
    if (!f.open(QIODevice::ReadOnly)) {
        if (errOut) *errOut = QStringLiteral("Could not open archive: %1").arg(archivePath);
        return false;
    }
    if (f.size() > kMaxArchiveBytes) {
        if (errOut) *errOut = QStringLiteral("Archive exceeds the 64 MB maximum package size.");
        return false;
    }
    const QByteArray raw = f.readAll();
    if (raw.size() < 22) {
        if (errOut) *errOut = QStringLiteral("Archive file is too small or corrupted.");
        return false;
    }

    // Handle Chrome CRX2/CRX3 wrapper by finding the embedded ZIP payload starting at PK\x03\x04
    qsizetype zipOffset = 0;
    if (raw.startsWith("Cr24")) {
        const qsizetype pkPos = raw.indexOf(QByteArray("\x50\x4b\x03\x04", 4));
        if (pkPos < 0) {
            if (errOut) *errOut = QStringLiteral("CRX file does not contain an embedded ZIP archive.");
            return false;
        }
        zipOffset = pkPos;
    }

    const uchar *buf = reinterpret_cast<const uchar *>(raw.constData()) + zipOffset;
    const qsizetype len = raw.size() - zipOffset;
    if (len < 22) {
        if (errOut) *errOut = QStringLiteral("Invalid ZIP payload.");
        return false;
    }

    // Search backwards for End of Central Directory record (PK\x05\x06)
    qsizetype eocdPos = -1;
    const qsizetype minSearch = qMax<qsizetype>(0, len - 65558);
    for (qsizetype i = len - 22; i >= minSearch; --i) {
        if (buf[i] == 0x50 && buf[i + 1] == 0x4b && buf[i + 2] == 0x05 && buf[i + 3] == 0x06) {
            eocdPos = i;
            break;
        }
    }
    if (eocdPos < 0) {
        if (errOut) *errOut = QStringLiteral("ZIP End-of-Central-Directory signature not found.");
        return false;
    }

    const quint16 entryCount = readLE16(buf + eocdPos + 10);
    if (entryCount > kMaxZipEntries) {
        if (errOut) *errOut = QStringLiteral("Archive contains too many entries (limit: %1).").arg(kMaxZipEntries);
        return false;
    }
    const quint32 cdSize = readLE32(buf + eocdPos + 12);
    const quint32 cdOffset = readLE32(buf + eocdPos + 16);
    if (static_cast<qsizetype>(cdOffset) + static_cast<qsizetype>(cdSize) > len) {
        if (errOut) *errOut = QStringLiteral("Corrupted ZIP central directory bounds.");
        return false;
    }

    QDir().mkpath(destDir);
    const QString canonicalDest = QDir(destDir).absolutePath();
    qsizetype totalExtractedBytes = 0;

    qsizetype pos = cdOffset;
    for (quint16 e = 0; e < entryCount; ++e) {
        if (pos + 46 > len) break;
        if (buf[pos] != 0x50 || buf[pos + 1] != 0x4b || buf[pos + 2] != 0x01 || buf[pos + 3] != 0x02) {
            break;
        }
        const quint16 method = readLE16(buf + pos + 10);
        const quint32 compSize = readLE32(buf + pos + 20);
        const quint32 uncompSize = readLE32(buf + pos + 24);
        const quint16 nameLen = readLE16(buf + pos + 28);
        const quint16 extraLen = readLE16(buf + pos + 30);
        const quint16 commentLen = readLE16(buf + pos + 32);
        const quint32 localOffset = readLE32(buf + pos + 42);

        if (pos + 46 + nameLen > len) break;
        const QString entryName = QString::fromUtf8(reinterpret_cast<const char *>(buf + pos + 46), nameLen);
        pos += 46 + nameLen + extraLen + commentLen;

        // Guard against Zip-Slip path traversal
        QString cleanRel = QDir::cleanPath(entryName);
        if (cleanRel.isEmpty() || cleanRel.startsWith(QLatin1String("..")) || QDir::isAbsolutePath(cleanRel)) {
            continue;
        }

        const QString targetPath = QDir(canonicalDest).filePath(cleanRel);
        if (entryName.endsWith(QLatin1Char('/'))) {
            QDir().mkpath(targetPath);
            continue;
        }

        // Guard against ZIP bombs via declared uncompressed size
        if (static_cast<qsizetype>(uncompSize) > kMaxSingleFileBytes) {
            if (errOut) *errOut = QStringLiteral("Archive entry '%1' exceeds the 32 MB single-file limit.").arg(entryName);
            return false;
        }
        if (totalExtractedBytes + static_cast<qsizetype>(uncompSize) > kMaxTotalExtractBytes) {
            if (errOut) *errOut = QStringLiteral("Archive exceeds the 128 MB total extracted size limit.");
            return false;
        }

        // Read local file header to locate compressed data start
        if (static_cast<qsizetype>(localOffset) + 30 > len) continue;
        if (buf[localOffset] != 0x50 || buf[localOffset + 1] != 0x4b ||
            buf[localOffset + 2] != 0x03 || buf[localOffset + 3] != 0x04) {
            continue;
        }
        const quint16 lNameLen = readLE16(buf + localOffset + 26);
        const quint16 lExtraLen = readLE16(buf + localOffset + 28);
        const qsizetype dataStart = static_cast<qsizetype>(localOffset) + 30 + lNameLen + lExtraLen;
        if (dataStart + static_cast<qsizetype>(compSize) > len) continue;

        QByteArray outBytes;
        if (method == 0) {
            // Stored (uncompressed)
            if (static_cast<qsizetype>(compSize) > kMaxSingleFileBytes ||
                totalExtractedBytes + static_cast<qsizetype>(compSize) > kMaxTotalExtractBytes) {
                if (errOut) *errOut = QStringLiteral("Archive entry '%1' exceeds extraction size limits.").arg(entryName);
                return false;
            }
            outBytes = QByteArray(reinterpret_cast<const char *>(buf + dataStart), static_cast<int>(compSize));
        } else if (method == 8) {
            // Deflate via zlib raw stream (-MAX_WBITS) with strict streaming cap
            z_stream zs;
            std::memset(&zs, 0, sizeof(zs));
            if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) {
                if (errOut) *errOut = QStringLiteral("zlib inflateInit2 failed.");
                return false;
            }
            const qsizetype initialCap = qMin<qsizetype>(qMax<qsizetype>(uncompSize, 1), 1024 * 1024);
            outBytes.resize(static_cast<int>(initialCap));
            zs.next_in = const_cast<Bytef *>(reinterpret_cast<const Bytef *>(buf + dataStart));
            zs.avail_in = compSize;

            int ret = Z_OK;
            qsizetype totalOut = 0;
            while (ret == Z_OK) {
                if (totalOut >= outBytes.size()) {
                    const qsizetype nextSize = qMin<qsizetype>(outBytes.size() * 2 + 4096, kMaxSingleFileBytes + 1);
                    if (nextSize <= outBytes.size()) {
                        inflateEnd(&zs);
                        if (errOut) *errOut = QStringLiteral("Inflated entry '%1' exceeded 32 MB limit.").arg(entryName);
                        return false;
                    }
                    outBytes.resize(static_cast<int>(nextSize));
                }
                zs.next_out = reinterpret_cast<Bytef *>(outBytes.data() + totalOut);
                zs.avail_out = static_cast<uInt>(outBytes.size() - totalOut);
                ret = inflate(&zs, Z_NO_FLUSH);
                totalOut = static_cast<qsizetype>(zs.total_out);
                if (totalOut > kMaxSingleFileBytes || totalExtractedBytes + totalOut > kMaxTotalExtractBytes) {
                    inflateEnd(&zs);
                    if (errOut) *errOut = QStringLiteral("Inflated entry '%1' exceeded extraction size limits.").arg(entryName);
                    return false;
                }
                if (ret == Z_STREAM_END) break;
                if (ret != Z_OK && ret != Z_BUF_ERROR) {
                    inflateEnd(&zs);
                    if (errOut) *errOut = QStringLiteral("Failed to inflate entry '%1'.").arg(entryName);
                    return false;
                }
            }
            inflateEnd(&zs);
            outBytes.resize(static_cast<int>(totalOut));
        } else {
            continue; // Unsupported compression method
        }

        totalExtractedBytes += outBytes.size();
        QDir().mkpath(QFileInfo(targetPath).absolutePath());
        QFile outFile(targetPath);
        if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            if (errOut) *errOut = QStringLiteral("Could not write extracted file: %1").arg(targetPath);
            return false;
        }
        outFile.write(outBytes);
    }

    return true;
}

QString ExtensionManager::installFromFolder(const QString &dirPath, bool copyToManaged, QString *errOut) {
    if (!m_loaded) loadInstalled();

    QString sourceDir = QDir(dirPath).absolutePath();
    if (!QFile::exists(QDir(sourceDir).filePath(QStringLiteral("manifest.json")))) {
        // Check single nested folder (common in downloaded GitHub zips)
        QDir d(sourceDir);
        const QStringList subdirs = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        if (subdirs.size() == 1 && QFile::exists(d.filePath(subdirs.first() + QStringLiteral("/manifest.json")))) {
            sourceDir = d.filePath(subdirs.first());
        }
    }

    ExtensionInfo info;
    if (!parseManifest(sourceDir, info, errOut)) {
        return QString();
    }

    if (copyToManaged) {
        const QString targetDir = storageRoot() + QStringLiteral("/installed/") + info.id;
        QDir(targetDir).removeRecursively();
        if (!copyDirRecursive(sourceDir, targetDir)) {
            if (errOut) *errOut = QStringLiteral("Failed to copy extension files into managed storage.");
            return QString();
        }
        info.rootPath = QDir(targetDir).absolutePath();
        info.unpacked = false;
    } else {
        info.unpacked = true;
    }

    loadDnrRules(info.rootPath, info);
    info.enabled = true;

    // Replace existing extension with same ID if reinstalling/upgrading
    for (int i = 0; i < m_extensions.size(); ++i) {
        if (m_extensions[i].id == info.id) {
            m_extensions[i] = info;
            saveRegistry();
            Q_EMIT extensionsChanged();
            return info.id;
        }
    }

    m_extensions.append(info);
    saveRegistry();
    Q_EMIT extensionsChanged();
    return info.id;
}

bool ExtensionManager::inspectPackage(const QString &archivePath, ExtensionInfo &outInfo, QString *errOut) const {
    const QString stagingDir = storageRoot() + QStringLiteral("/inspect/") +
                               QUuid::createUuid().toString(QUuid::Id128);
    if (!extractArchiveToDir(archivePath, stagingDir, errOut)) {
        QDir(stagingDir).removeRecursively();
        return false;
    }

    QString sourceDir = stagingDir;
    if (!QFile::exists(QDir(sourceDir).filePath(QStringLiteral("manifest.json")))) {
        QDir d(sourceDir);
        const QStringList subdirs = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        if (subdirs.size() == 1 && QFile::exists(d.filePath(subdirs.first() + QStringLiteral("/manifest.json")))) {
            sourceDir = d.filePath(subdirs.first());
        }
    }

    const bool ok = parseManifest(sourceDir, outInfo, errOut);
    QDir(stagingDir).removeRecursively();
    return ok;
}

QString ExtensionManager::formatPermissionSummary(const ExtensionInfo &info, const QString &sourceHost) {
    QStringList lines;
    lines << QStringLiteral("Extension: %1 (v%2, Manifest V%3)")
                 .arg(info.name, info.version, QString::number(info.manifestVersion));
    if (!sourceHost.isEmpty()) {
        lines << QStringLiteral("Source: %1").arg(sourceHost);
    }
    if (!info.description.isEmpty()) {
        lines << QStringLiteral("Description: %1").arg(info.description.left(180));
    }
    lines << QString();
    lines << QStringLiteral("Requested permissions:");
    if (info.permissions.isEmpty()) {
        lines << QStringLiteral("  • None");
    } else {
        for (const QString &p : info.permissions) {
            lines << QStringLiteral("  • %1").arg(p);
        }
    }

    QStringList sites = info.hostPermissions;
    for (const auto &cs : info.contentScripts) {
        for (const QString &m : cs.matches) {
            if (!sites.contains(m)) sites.append(m);
        }
    }
    lines << QString();
    lines << QStringLiteral("Site access:");
    if (sites.isEmpty()) {
        lines << QStringLiteral("  • No automatic site access");
    } else {
        const int limit = qMin(sites.size(), 8);
        for (int i = 0; i < limit; ++i) {
            lines << QStringLiteral("  • %1").arg(sites[i]);
        }
        if (sites.size() > limit) {
            lines << QStringLiteral("  • ... and %1 more").arg(sites.size() - limit);
        }
    }
    return lines.join(QLatin1Char('\n'));
}

QString ExtensionManager::installFromPackage(const QString &archivePath, QString *errOut) {
    if (!m_loaded) loadInstalled();

    const QString stagingDir = storageRoot() + QStringLiteral("/staging/") +
                               QUuid::createUuid().toString(QUuid::Id128);
    if (!extractArchiveToDir(archivePath, stagingDir, errOut)) {
        QDir(stagingDir).removeRecursively();
        return QString();
    }

    const QString id = installFromFolder(stagingDir, true /*copyToManaged*/, errOut);
    QDir(stagingDir).removeRecursively();
    return id;
}

bool ExtensionManager::isTrustedStoreDownloadUrl(const QUrl &url) {
    if (!url.isValid()) return false;
    // Require HTTPS for all remote extension downloads
    if (url.scheme().compare(QLatin1String("https"), Qt::CaseInsensitive) != 0) {
        return false;
    }
    const QString host = url.host().toLower();
    const QString path = url.path().toLower();
    if (host == QLatin1String("addons.mozilla.org") || host == QLatin1String("addons.cdn.mozilla.net")) {
        return true;
    }
    if (host == QLatin1String("chromewebstore.google.com")) {
        return true;
    }
    if (host == QLatin1String("chrome.google.com") && path.startsWith(QLatin1String("/webstore"))) {
        return true;
    }
    if (host == QLatin1String("clients2.google.com") && path.startsWith(QLatin1String("/service/update2/crx"))) {
        return true;
    }
    return false;
}

bool ExtensionManager::isExtensionInstallUrl(const QUrl &url) {
    if (!isTrustedStoreDownloadUrl(url)) return false;
    const QString host = url.host().toLower();
    const QString path = url.path().toLower();
    if (host == QLatin1String("addons.mozilla.org") &&
        (path.contains(QLatin1String("/downloads/file/")) || path.endsWith(QLatin1String(".xpi")))) {
        return true;
    }
    if (host == QLatin1String("addons.cdn.mozilla.net") && path.endsWith(QLatin1String(".xpi"))) {
        return true;
    }
    if (host == QLatin1String("clients2.google.com") && path.startsWith(QLatin1String("/service/update2/crx"))) {
        return true;
    }
    return false;
}

QString ExtensionManager::extractChromeStoreId(const QString &input) {
    const QString trimmed = input.trimmed();
    // Raw 32-character Chrome extension ID (lowercase a-p)
    QRegularExpression rawIdRe(QStringLiteral("^[a-p]{32}$"));
    if (rawIdRe.match(trimmed).hasMatch()) {
        return trimmed;
    }
    if (trimmed.contains(QLatin1String("chromewebstore.google.com"), Qt::CaseInsensitive) ||
        trimmed.contains(QLatin1String("chrome.google.com/webstore"), Qt::CaseInsensitive)) {
        QRegularExpression urlIdRe(QStringLiteral("/([a-p]{32})(?:[/?#]|$)"));
        auto m = urlIdRe.match(trimmed);
        if (m.hasMatch()) return m.captured(1);
    }
    return QString();
}

QString ExtensionManager::extractFirefoxAmoSlug(const QString &input) {
    const QString trimmed = input.trimmed();
    if (!trimmed.contains(QLatin1String("addons.mozilla.org"), Qt::CaseInsensitive)) {
        return QString();
    }
    QRegularExpression re(QStringLiteral("/addon/([^/?#]+)"));
    auto m = re.match(trimmed);
    return m.hasMatch() ? m.captured(1) : QString();
}

static QString pickLocalizedJsonString(const QJsonValue &val) {
    if (val.isString()) return val.toString();
    if (val.isObject()) {
        const QJsonObject o = val.toObject();
        if (o.contains(QStringLiteral("en-US"))) return o.value(QStringLiteral("en-US")).toString();
        if (o.contains(QStringLiteral("en"))) return o.value(QStringLiteral("en")).toString();
        if (!o.isEmpty()) return o.begin().value().toString();
    }
    return QString();
}

void ExtensionManager::downloadAndInstallPackage(const QUrl &pkgUrl, const QString &displayLabel, bool requireConfirmation) {
    if (!isTrustedStoreDownloadUrl(pkgUrl)) {
        Q_EMIT installFromUrlFinished(
            false, QString(),
            QStringLiteral("Blocked: remote extension installs require HTTPS from Firefox Add-ons or Chrome Web Store."));
        return;
    }
    QNetworkRequest req(pkgUrl);
    req.setTransferTimeout(25000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Hooda/0.3"));

    QNetworkReply *reply = KIO::TransferJob::networkManager()->get(req);
    const QString sourceHost = pkgUrl.host();
    connect(reply, &QNetworkReply::finished, this, [this, reply, displayLabel, sourceHost, requireConfirmation]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            Q_EMIT installFromUrlFinished(false, QString(),
                QStringLiteral("Could not download %1: %2").arg(displayLabel, reply->errorString()));
            return;
        }
        // Ensure final redirected destination remained HTTPS
        if (reply->url().scheme().compare(QLatin1String("https"), Qt::CaseInsensitive) != 0) {
            Q_EMIT installFromUrlFinished(false, QString(),
                QStringLiteral("Blocked: extension download redirected to an insecure URL."));
            return;
        }
        const QByteArray bytes = reply->readAll();
        if (bytes.size() < 22 || bytes.size() > 64 * 1024 * 1024) {
            Q_EMIT installFromUrlFinished(false, QString(),
                QStringLiteral("Downloaded file for %1 was empty, invalid, or exceeded 64 MB.").arg(displayLabel));
            return;
        }

        const QString dlDir = storageRoot() + QStringLiteral("/downloads");
        QDir().mkpath(dlDir);
        const QString tmpPath = dlDir + QLatin1Char('/') + QUuid::createUuid().toString(QUuid::Id128) + QStringLiteral(".pkg");
        QFile f(tmpPath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            Q_EMIT installFromUrlFinished(false, QString(), QStringLiteral("Could not save downloaded extension package."));
            return;
        }
        f.write(bytes);
        f.close();

        ExtensionInfo preview;
        QString inspectErr;
        if (!inspectPackage(tmpPath, preview, &inspectErr)) {
            QFile::remove(tmpPath);
            Q_EMIT installFromUrlFinished(false, QString(), QStringLiteral("Invalid extension package: %1").arg(inspectErr));
            return;
        }

        if (requireConfirmation) {
            Q_EMIT packageReadyForConfirmation(tmpPath, preview, sourceHost);
            return;
        }

        commitPendingPackage(tmpPath);
    });
}

void ExtensionManager::commitPendingPackage(const QString &tempPath) {
    if (tempPath.isEmpty() || !QFile::exists(tempPath)) {
        Q_EMIT installFromUrlFinished(false, QString(), QStringLiteral("Pending extension package no longer exists."));
        return;
    }
    QString err;
    const QString id = installFromPackage(tempPath, &err);
    QFile::remove(tempPath);
    if (id.isEmpty()) {
        Q_EMIT installFromUrlFinished(false, QString(), QStringLiteral("Install failed: %1").arg(err));
    } else {
        Q_EMIT installFromUrlFinished(true, id, QStringLiteral("Installed %1.").arg(id));
    }
}

void ExtensionManager::discardPendingPackage(const QString &tempPath) {
    if (!tempPath.isEmpty() && QFile::exists(tempPath)) {
        QFile::remove(tempPath);
    }
    Q_EMIT installFromUrlFinished(false, QString(), QStringLiteral("Extension install cancelled."));
}

void ExtensionManager::installFromUrl(const QUrl &url, bool requireConfirmation) {
    const QString raw = url.toString().trimmed();
    if (raw.isEmpty()) {
        Q_EMIT installFromUrlFinished(false, QString(), QStringLiteral("Enter a store URL or Chrome extension ID."));
        return;
    }

    // 1. Chrome Web Store HTTPS URL or 32-char extension ID -> official HTTPS CRX3 download endpoint
    const bool isRawChromeId = QRegularExpression(QStringLiteral("^[a-p]{32}$")).match(raw).hasMatch();
    if (!isRawChromeId && url.scheme().compare(QLatin1String("https"), Qt::CaseInsensitive) != 0) {
        Q_EMIT installFromUrlFinished(
            false, QString(),
            QStringLiteral("Blocked: remote extension installs require HTTPS."));
        return;
    }

    const QString chromeId = extractChromeStoreId(raw);
    if (!chromeId.isEmpty()) {
        const QUrl crxUrl(QStringLiteral(
            "https://clients2.google.com/service/update2/crx?response=redirect&acceptformat=crx2,crx3&prodversion=131.0&x=id%3D%1%26uc")
            .arg(chromeId));
        downloadAndInstallPackage(crxUrl, QStringLiteral("Chrome extension %1").arg(chromeId), requireConfirmation);
        return;
    }

    // 2. Firefox Add-ons (AMO) HTTPS detail page -> query AMO v5 API for latest signed .xpi URL
    const QString amoSlug = extractFirefoxAmoSlug(raw);
    if (!amoSlug.isEmpty() && url.host().compare(QLatin1String("addons.mozilla.org"), Qt::CaseInsensitive) == 0) {
        const QUrl apiUrl(QStringLiteral("https://addons.mozilla.org/api/v5/addons/addon/%1/")
                              .arg(QString::fromUtf8(QUrl::toPercentEncoding(amoSlug))));
        QNetworkRequest req(apiUrl);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Hooda/0.3"));
        QNetworkReply *reply = KIO::TransferJob::networkManager()->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, amoSlug, requireConfirmation]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                Q_EMIT installFromUrlFinished(false, QString(),
                    QStringLiteral("Could not look up Firefox add-on '%1': %2").arg(amoSlug, reply->errorString()));
                return;
            }
            const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
            const QString xpiUrl = obj.value(QStringLiteral("current_version")).toObject()
                                      .value(QStringLiteral("file")).toObject()
                                      .value(QStringLiteral("url")).toString();
            if (xpiUrl.isEmpty()) {
                Q_EMIT installFromUrlFinished(false, QString(),
                    QStringLiteral("No downloadable .xpi file found for '%1'.").arg(amoSlug));
                return;
            }
            downloadAndInstallPackage(QUrl(xpiUrl), amoSlug, requireConfirmation);
        });
        return;
    }

    // 3. Direct trusted HTTPS store package URL only (AMO / Chrome Web Store)
    if (!isTrustedStoreDownloadUrl(url)) {
        Q_EMIT installFromUrlFinished(
            false, QString(),
            QStringLiteral("Blocked: remote installs are only allowed over HTTPS from Firefox Add-ons or Chrome Web Store. Use 'Install local file' for local packages."));
        return;
    }
    downloadAndInstallPackage(url, url.fileName().isEmpty() ? raw : url.fileName(), requireConfirmation);
}

void ExtensionManager::searchFirefoxStore(const QString &query) {
    const QString q = query.trimmed();
    if (q.isEmpty()) {
        Q_EMIT storeSearchFinished({}, QStringLiteral("Enter a search term."));
        return;
    }

    QUrl apiUrl(QStringLiteral("https://addons.mozilla.org/api/v5/addons/search/"));
    QUrlQuery uq;
    uq.addQueryItem(QStringLiteral("q"), q);
    uq.addQueryItem(QStringLiteral("type"), QStringLiteral("extension"));
    uq.addQueryItem(QStringLiteral("page_size"), QStringLiteral("12"));
    apiUrl.setQuery(uq);

    QNetworkRequest req(apiUrl);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Hooda/0.3"));

    QNetworkReply *reply = KIO::TransferJob::networkManager()->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            Q_EMIT storeSearchFinished({}, QStringLiteral("Store search failed: %1").arg(reply->errorString()));
            return;
        }
        const QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
        const QJsonArray resultsArr = root.value(QStringLiteral("results")).toArray();

        QVector<StoreExtensionItem> out;
        for (const QJsonValue &rv : resultsArr) {
            if (!rv.isObject()) continue;
            const QJsonObject o = rv.toObject();
            const QJsonObject curVer = o.value(QStringLiteral("current_version")).toObject();
            const QString dlUrl = curVer.value(QStringLiteral("file")).toObject()
                                        .value(QStringLiteral("url")).toString();
            if (dlUrl.isEmpty()) continue;

            StoreExtensionItem item;
            item.slug = o.value(QStringLiteral("slug")).toString();
            item.name = pickLocalizedJsonString(o.value(QStringLiteral("name")));
            item.summary = pickLocalizedJsonString(o.value(QStringLiteral("summary")));
            item.version = curVer.value(QStringLiteral("version")).toString();
            item.downloadUrl = dlUrl;
            item.pageUrl = o.value(QStringLiteral("url")).toString();
            item.users = o.value(QStringLiteral("average_daily_users")).toInt(0);
            item.source = QStringLiteral("Firefox Add-ons");
            if (!item.name.isEmpty()) {
                out.append(item);
            }
        }
        Q_EMIT storeSearchFinished(out, out.isEmpty() ? QStringLiteral("No extensions matched that search.") : QString());
    });
}

bool ExtensionManager::setExtensionEnabled(const QString &id, bool enabled) {
    for (auto &ext : m_extensions) {
        if (ext.id == id) {
            if (ext.enabled != enabled) {
                ext.enabled = enabled;
                saveRegistry();
                Q_EMIT extensionsChanged();
            }
            return true;
        }
    }
    return false;
}

bool ExtensionManager::removeExtension(const QString &id) {
    for (int i = 0; i < m_extensions.size(); ++i) {
        if (m_extensions[i].id == id) {
            const ExtensionInfo removed = m_extensions.takeAt(i);
            if (!removed.unpacked && removed.rootPath.startsWith(storageRoot())) {
                QDir(removed.rootPath).removeRecursively();
            }
            QFile::remove(storageFilePath(id));
            saveRegistry();
            Q_EMIT extensionsChanged();
            return true;
        }
    }
    return false;
}

bool ExtensionManager::matchesUrlPattern(const QString &pattern, const QUrl &url) {
    const QString p = pattern.trimmed();
    if (p.isEmpty() || !url.isValid()) return false;
    if (p == QLatin1String("<all_urls>")) {
        const QString sc = url.scheme().toLower();
        return sc == QLatin1String("http") || sc == QLatin1String("https") || sc == QLatin1String("file");
    }

    const int sep = p.indexOf(QStringLiteral("://"));
    if (sep < 0) return false;

    const QString patScheme = p.left(sep).toLower();
    const QString rest = p.mid(sep + 3);
    const int slashIdx = rest.indexOf(QLatin1Char('/'));
    if (slashIdx < 0) return false;

    const QString patHost = rest.left(slashIdx).toLower();
    const QString patPath = rest.mid(slashIdx);

    const QString urlScheme = url.scheme().toLower();
    if (patScheme == QLatin1String("*")) {
        if (urlScheme != QLatin1String("http") && urlScheme != QLatin1String("https")) return false;
    } else if (patScheme != urlScheme) {
        return false;
    }

    if (patScheme != QLatin1String("file")) {
        const QString urlHost = url.host().toLower();
        if (patHost == QLatin1String("*")) {
            // matches any host
        } else if (patHost.startsWith(QLatin1String("*."))) {
            const QString suffix = patHost.mid(2);
            if (urlHost != suffix && !urlHost.endsWith(QLatin1Char('.') + suffix)) {
                return false;
            }
        } else if (patHost != urlHost) {
            return false;
        }
    }

    QString urlPath = url.path();
    if (urlPath.isEmpty()) urlPath = QStringLiteral("/");
    if (url.hasQuery()) urlPath += QLatin1Char('?') + url.query();

    return wildcardMatch(patPath, urlPath, Qt::CaseSensitive);
}

bool ExtensionManager::shouldBlockUrl(const QUrl &url, QString *matchedExtIdOut) {
    if (!m_loaded) loadInstalled();
    if (!url.isValid() || url.isLocalFile()) return false;

    const QString fullUrl = url.toString();
    const QString host = url.host().toLower();

    for (const auto &ext : m_extensions) {
        if (!ext.enabled || ext.blockRules.isEmpty()) continue;
        for (const auto &rule : ext.blockRules) {
            if (rule.actionType != QLatin1String("block")) continue;

            // Check excluded domains
            bool excluded = false;
            for (const QString &ed : rule.excludedDomains) {
                const QString d = ed.toLower();
                if (host == d || host.endsWith(QLatin1Char('.') + d)) {
                    excluded = true;
                    break;
                }
            }
            if (excluded) continue;

            // Check requestDomains if specified
            if (!rule.requestDomains.isEmpty()) {
                bool domainOk = false;
                for (const QString &rd : rule.requestDomains) {
                    const QString d = rd.toLower();
                    if (host == d || host.endsWith(QLatin1Char('.') + d)) {
                        domainOk = true;
                        break;
                    }
                }
                if (!domainOk) continue;
            }

            // Check urlFilter (Adblock / Chrome DNR syntax: ||domain^, * wildcards, or substring)
            bool matched = rule.urlFilter.isEmpty();
            if (!matched) {
                QString flt = rule.urlFilter;
                if (flt.startsWith(QLatin1String("||"))) {
                    QString dom = flt.mid(2);
                    dom.remove(QLatin1Char('^'));
                    const int slash = dom.indexOf(QLatin1Char('/'));
                    if (slash < 0) {
                        const QString d = dom.toLower();
                        matched = (host == d || host.endsWith(QLatin1Char('.') + d));
                    } else {
                        matched = fullUrl.contains(dom, Qt::CaseInsensitive);
                    }
                } else if (flt.contains(QLatin1Char('*'))) {
                    QString pat = flt;
                    pat.remove(QLatin1Char('^'));
                    matched = wildcardMatch(QStringLiteral("*") + pat + QStringLiteral("*"), fullUrl, Qt::CaseInsensitive);
                } else {
                    QString sub = flt;
                    sub.remove(QLatin1Char('^'));
                    matched = fullUrl.contains(sub, Qt::CaseInsensitive);
                }
            }

            if (matched) {
                ++m_blockedCount;
                if (matchedExtIdOut) *matchedExtIdOut = ext.id;
                Q_EMIT requestBlocked(ext.id, url);
                return true;
            }
        }
    }
    return false;
}

int ExtensionManager::injectIntoPart(KHTMLPart *part, const QUrl &url) {
    if (!m_loaded) loadInstalled();
    if (!part || !url.isValid()) return 0;

    auto *doc = static_cast<DOM::DocumentImpl *>(part->document().handle());
    if (!doc) return 0;

    KJSProxy *proxy = KJSProxy::proxy(part);
    NeoNexus::JS::Runtime *rt = proxy ? proxy->nexusRuntime() : nullptr;

    int injectedCount = 0;
    bool stylesAdded = false;

    for (const auto &ext : m_extensions) {
        if (!ext.enabled || ext.contentScripts.isEmpty()) continue;

        bool extInjected = false;
        for (const auto &rule : ext.contentScripts) {
            bool ok = false;
            for (const QString &m : rule.matches) {
                if (matchesUrlPattern(m, url)) {
                    ok = true;
                    break;
                }
            }
            if (!ok) continue;
            for (const QString &ex : rule.excludeMatches) {
                if (matchesUrlPattern(ex, url)) {
                    ok = false;
                    break;
                }
            }
            if (!ok) continue;

            // 1. Inject CSS files as <style data-hooda-ext="...">
            DOM::NodeImpl *styleTarget = doc->getElementsByTagName("head")->item(0);
            if (!styleTarget) styleTarget = doc->documentElement();

            for (const QString &cssRel : rule.cssFiles) {
                QFile cf(QDir(ext.rootPath).filePath(cssRel));
                if (!cf.open(QIODevice::ReadOnly)) continue;
                const QString cssText = QString::fromUtf8(cf.readAll());
                if (cssText.isEmpty() || !styleTarget) continue;

                int ec = 0;
                DOM::ElementImpl *styleEl = doc->createElement(DOM::DOMString("style"), &ec);
                if (styleEl && ec == 0) {
                    styleEl->setAttribute(DOM::DOMString("data-hooda-ext"), DOM::DOMString(ext.id), ec);
                    DOM::TextImpl *tn = doc->createTextNode(DOM::DOMString(cssText));
                    styleEl->appendChild(tn, ec);
                    styleTarget->appendChild(styleEl, ec);
                    stylesAdded = true;
                    extInjected = true;
                }
            }

            // 2. Inject JS files inside an isolated QuickJS world (separate JSContext per extension)
            if (rt) {
                for (const QString &jsRel : rule.jsFiles) {
                    QFile jf(QDir(ext.rootPath).filePath(jsRel));
                    if (!jf.open(QIODevice::ReadOnly)) continue;
                    const QString jsCode = QString::fromUtf8(jf.readAll());
                    if (jsCode.isEmpty()) continue;

                    rt->evaluateContentScript(ext.id, QStringLiteral("hooda-ext://%1/%2").arg(ext.id, jsRel), jsCode);
                    extInjected = true;
                }
            }
        }
        if (extInjected) {
            ++injectedCount;
        }
    }

    if (stylesAdded) {
        doc->updateStyleSelector(true);
        doc->updateRendering();
    }
    return injectedCount;
}

QString ExtensionManager::resolveExtensionUrl(const QString &extId, const QString &relativePath) const {
    const ExtensionInfo *ext = findById(extId);
    if (!ext) return QString();
    QString rel = relativePath;
    while (rel.startsWith(QLatin1Char('/'))) rel.remove(0, 1);
    return QUrl::fromLocalFile(QDir(ext->rootPath).filePath(rel)).toString();
}

QString ExtensionManager::getI18nMessage(const QString &extId, const QString &messageName) const {
    const ExtensionInfo *ext = findById(extId);
    if (!ext || messageName.isEmpty()) return QString();
    const QString locPath = QDir(ext->rootPath).filePath(QStringLiteral("_locales/en/messages.json"));
    QFile f(locPath);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    return root.value(messageName).toObject().value(QStringLiteral("message")).toString();
}

QString ExtensionManager::buildPopupDocumentHtml(const QString &extId, QUrl *baseUrlOut) const {
    const ExtensionInfo *ext = findById(extId);
    if (!ext) return QString();

    if (ext->actionPopup.isEmpty()) {
        if (baseUrlOut) *baseUrlOut = QUrl::fromLocalFile(ext->rootPath + QLatin1Char('/'));
        return QStringLiteral(
            "<!DOCTYPE html><html><head><meta charset='utf-8'>"
            "<style>body{font-family:sans-serif;padding:14px;background:#0f172a;color:#e2e8f0;margin:0;}"
            "h3{margin:0 0 6px;color:#38bdf8;}p{margin:0;font-size:13px;color:#94a3b8;}</style></head>"
            "<body><h3>%1</h3><p>Version %2 (MV%3) — Active in Hooda</p></body></html>"
        ).arg(ext->name.toHtmlEscaped(), ext->version.toHtmlEscaped(), QString::number(ext->manifestVersion));
    }

    const QString popupFullPath = QDir(ext->rootPath).filePath(ext->actionPopup);
    if (baseUrlOut) {
        *baseUrlOut = QUrl::fromLocalFile(popupFullPath);
    }

    QFile pf(popupFullPath);
    if (!pf.open(QIODevice::ReadOnly)) {
        return QStringLiteral("<html><body><p>Could not open popup: %1</p></body></html>")
            .arg(ext->actionPopup.toHtmlEscaped());
    }

    return QString::fromUtf8(pf.readAll());
}

QJsonObject ExtensionManager::readStorageFile(const QString &extId) const {
    QFile f(storageFilePath(extId));
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
        return QJsonObject();
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    return doc.isObject() ? doc.object() : QJsonObject();
}

void ExtensionManager::writeStorageFile(const QString &extId, const QJsonObject &obj) const {
    const QString path = storageFilePath(extId);
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    }
}

QJsonObject ExtensionManager::storageGet(const QString &extId, const QStringList &keys) const {
    const QJsonObject all = readStorageFile(extId);
    if (keys.isEmpty()) {
        return all;
    }
    QJsonObject out;
    for (const QString &k : keys) {
        if (all.contains(k)) {
            out.insert(k, all.value(k));
        }
    }
    return out;
}

void ExtensionManager::storageSet(const QString &extId, const QJsonObject &items) {
    QJsonObject all = readStorageFile(extId);
    for (auto it = items.begin(); it != items.end(); ++it) {
        all.insert(it.key(), it.value());
    }
    writeStorageFile(extId, all);
}

void ExtensionManager::storageRemove(const QString &extId, const QStringList &keys) {
    QJsonObject all = readStorageFile(extId);
    for (const QString &k : keys) {
        all.remove(k);
    }
    writeStorageFile(extId, all);
}

void ExtensionManager::storageClear(const QString &extId) {
    writeStorageFile(extId, QJsonObject());
}

void ExtensionManager::setTabCallbacks(std::function<QJsonArray()> queryCb,
                                       std::function<void(const QString &)> createCb) {
    m_tabsQueryCb = std::move(queryCb);
    m_tabsCreateCb = std::move(createCb);
}

QJsonArray ExtensionManager::queryTabs() const {
    if (m_tabsQueryCb) {
        return m_tabsQueryCb();
    }
    return QJsonArray();
}

void ExtensionManager::requestCreateTab(const QString &url) {
    if (m_tabsCreateCb && !url.isEmpty()) {
        m_tabsCreateCb(url);
    }
}

} // namespace Hooda
