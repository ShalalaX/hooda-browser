#ifndef HOODA_EXTENSION_MANAGER_H
#define HOODA_EXTENSION_MANAGER_H

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>
#include <functional>

class KHTMLPart;

namespace Hooda {

struct ContentScriptRule {
    QStringList matches;
    QStringList excludeMatches;
    QStringList jsFiles;
    QStringList cssFiles;
    QString runAt = QStringLiteral("document_idle");
    bool allFrames = false;
};

struct NetworkBlockRule {
    int id = 0;
    QString urlFilter;
    QStringList requestDomains;
    QStringList excludedDomains;
    QString actionType = QStringLiteral("block");
};

struct ExtensionInfo {
    QString id;
    QString name;
    QString version;
    QString description;
    int manifestVersion = 3;
    QString rootPath;
    bool enabled = true;
    bool unpacked = false;

    QStringList permissions;
    QStringList hostPermissions;
    QVector<ContentScriptRule> contentScripts;
    QStringList backgroundScripts;

    QString actionTitle;
    QString actionPopup; // relative path inside rootPath
    QString actionIcon;  // relative path inside rootPath

    QVector<NetworkBlockRule> blockRules;
    QJsonObject rawManifest;
};

struct StoreExtensionItem {
    QString slug;
    QString name;
    QString summary;
    QString version;
    QString downloadUrl;
    QString pageUrl;
    QString source;
    int users = 0;
};

// Hooda WebExtensions Engine v1
// Natively translates & runs Chrome (MV2/MV3, .crx/.zip/unpacked) and
// Firefox (MV2/MV3, .xpi/.zip/unpacked) WebExtensions on KHTML + NexusJS (QuickJS-ng).
class ExtensionManager : public QObject {
    Q_OBJECT
public:
    static ExtensionManager &instance();

    // Configure custom storage root (useful for tests or portable profiles)
    void setStorageRoot(const QString &dirPath);
    QString storageRoot() const;

    void loadInstalled();
    void saveRegistry();

    QVector<ExtensionInfo> extensions() const { return m_extensions; }
    const ExtensionInfo *findById(const QString &id) const;

    // Install from an unpacked directory containing manifest.json
    // Returns extension id on success, or empty string on error.
    QString installFromFolder(const QString &dirPath, bool copyToManaged = false, QString *errOut = nullptr);

    // Install from a packaged .zip, .xpi (Firefox), or .crx (Chrome CRX2/CRX3) archive
    // Returns extension id on success, or empty string on error.
    QString installFromPackage(const QString &archivePath, QString *errOut = nullptr);

    // Async install from Firefox Add-ons URL, Chrome Web Store URL, or direct .xpi/.crx/.zip URL
    void installFromUrl(const QUrl &url);
    static bool isExtensionInstallUrl(const QUrl &url);
    static QString extractChromeStoreId(const QString &input);
    static QString extractFirefoxAmoSlug(const QString &input);

    // Async search against Mozilla's public Firefox Add-ons (AMO) catalog
    void searchFirefoxStore(const QString &query);

    bool setExtensionEnabled(const QString &id, bool enabled);
    bool removeExtension(const QString &id);

    // URL matching per W3C / Chrome / Firefox WebExtensions match-pattern spec
    static bool matchesUrlPattern(const QString &pattern, const QUrl &url);

    // Pure C++17 + zlib archive extractor supporting .zip, .xpi, and Chrome .crx (CRX2/CRX3)
    static bool extractArchiveToDir(const QString &archivePath, const QString &destDir, QString *errOut = nullptr);

    // Network blocking hook (declarative_net_request rules) called by KIO::TransferJob
    bool shouldBlockUrl(const QUrl &url, QString *matchedExtIdOut = nullptr);
    int totalBlockedCount() const { return m_blockedCount; }
    void resetBlockedCount() { m_blockedCount = 0; }

    // Inject matching CSS and JS content scripts into a KHTMLPart for the given page URL
    int injectIntoPart(KHTMLPart *part, const QUrl &url);

    // Resolve an extension-relative resource path to a file:// URL
    QString resolveExtensionUrl(const QString &extId, const QString &relativePath) const;

    // Localized message lookup (_locales/en/messages.json)
    QString getI18nMessage(const QString &extId, const QString &messageName) const;

    // Load popup HTML and prepare it with chrome/browser APIs for an extension toolbar popup
    QString buildPopupDocumentHtml(const QString &extId, QUrl *baseUrlOut = nullptr) const;

    // Per-extension persistent storage (chrome.storage.local / browser.storage.local / storage.sync)
    QJsonObject storageGet(const QString &extId, const QStringList &keys) const;
    void storageSet(const QString &extId, const QJsonObject &items);
    void storageRemove(const QString &extId, const QStringList &keys);
    void storageClear(const QString &extId);

    // Browser UI tab integration callbacks for chrome.tabs.query / chrome.tabs.create
    void setTabCallbacks(std::function<QJsonArray()> queryCb,
                         std::function<void(const QString &)> createCb);
    QJsonArray queryTabs() const;
    void requestCreateTab(const QString &url);

Q_SIGNALS:
    void extensionsChanged();
    void requestBlocked(const QString &extId, const QUrl &url);
    void installFromUrlFinished(bool ok, const QString &extId, const QString &message);
    void storeSearchFinished(const QVector<Hooda::StoreExtensionItem> &results, const QString &error);

private:
    explicit ExtensionManager(QObject *parent = nullptr);
    void downloadAndInstallPackage(const QUrl &pkgUrl, const QString &displayLabel);

    bool parseManifest(const QString &rootDir, ExtensionInfo &outInfo, QString *errOut) const;
    void loadDnrRules(const QString &rootDir, ExtensionInfo &info) const;
    QString storageFilePath(const QString &extId) const;
    QString registryFilePath() const;
    QJsonObject readStorageFile(const QString &extId) const;
    void writeStorageFile(const QString &extId, const QJsonObject &obj) const;

    QString m_storageRoot;
    bool m_loaded = false;
    QVector<ExtensionInfo> m_extensions;
    int m_blockedCount = 0;

    std::function<QJsonArray()> m_tabsQueryCb;
    std::function<void(const QString &)> m_tabsCreateCb;
};

} // namespace Hooda

#endif // HOODA_EXTENSION_MANAGER_H
