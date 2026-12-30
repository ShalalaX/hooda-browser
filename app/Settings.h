#ifndef NEONEXUS_SETTINGS_H
#define NEONEXUS_SETTINGS_H

#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

namespace NeoNexus {

struct SearchEnginePreset {
    QString id;
    QString name;
    QString urlTemplate; // uses %s for encoded query
};

struct Bookmark {
    QString title;
    QString url;
};

class BrowserSettings : public QObject {
    Q_OBJECT
public:
    enum class PageMode {
        Welcome = 0,
        Blank = 1,
        Custom = 2
    };

    enum class ThemeMode {
        Dark = 0,
        Light = 1,
        System = 2
    };

    enum class JsEngine {
        NexusJS = 0,   // QuickJS-ng (ES2023+)
        LegacyKJS = 1  // Classic KHTML KJS (ES3/ES5)
    };

    static BrowserSettings &instance();
    static QList<SearchEnginePreset> searchEnginePresets();

    void load();
    void save();

    // Appearance
    ThemeMode themeMode() const { return m_themeMode; }
    void setThemeMode(ThemeMode t) { m_themeMode = t; }
    bool showBookmarksBar() const { return m_showBookmarksBar; }
    void setShowBookmarksBar(bool b) { m_showBookmarksBar = b; }

    // Startup / Home
    PageMode homePageMode() const { return m_homePageMode; }
    void setHomePageMode(PageMode m) { m_homePageMode = m; }
    QString homePageCustomUrl() const { return m_homePageCustomUrl; }
    void setHomePageCustomUrl(const QString &u) { m_homePageCustomUrl = u; }
    QUrl resolvedHomeUrl() const;

    // New Tab
    PageMode newTabMode() const { return m_newTabMode; }
    void setNewTabMode(PageMode m) { m_newTabMode = m; }
    QString newTabCustomUrl() const { return m_newTabCustomUrl; }
    void setNewTabCustomUrl(const QString &u) { m_newTabCustomUrl = u; }
    QUrl resolvedNewTabUrl() const;

    // Search Engine
    QString searchEngineId() const { return m_searchEngineId; }
    void setSearchEngineId(const QString &id) { m_searchEngineId = id; }
    QString customSearchTemplate() const { return m_customSearchTemplate; }
    void setCustomSearchTemplate(const QString &tpl) { m_customSearchTemplate = tpl; }
    QString activeSearchEngineName() const;
    QString activeSearchTemplate() const;

    // Smart URL vs. Search resolver
    QUrl resolveAddressInput(const QString &rawInput) const;

    // Engine / Content
    JsEngine jsEngine() const { return m_jsEngine; }
    void setJsEngine(JsEngine e) { m_jsEngine = e; }
    bool javascriptEnabled() const { return m_jsEnabled; }
    void setJavascriptEnabled(bool b) { m_jsEnabled = b; }
    bool autoLoadImages() const { return m_autoLoadImages; }
    void setAutoLoadImages(bool b) { m_autoLoadImages = b; }
    bool hardwareAcceleration() const { return m_hardwareAcceleration; }
    void setHardwareAcceleration(bool b) { m_hardwareAcceleration = b; }
    int defaultZoomPercent() const { return m_defaultZoom; }
    void setDefaultZoomPercent(int z) { m_defaultZoom = z; }

    // Bookmarks
    const QList<Bookmark> &bookmarks() const { return m_bookmarks; }
    bool isBookmarked(const QString &url) const;
    void addBookmark(const QString &title, const QString &url);
    void removeBookmark(const QString &url);

    // Privacy data actions
    void clearCookies();
    void clearLocalStorage();

Q_SIGNALS:
    void settingsChanged();
    void bookmarksChanged();

private:
    explicit BrowserSettings(QObject *parent = nullptr);
    void syncEngineGlobals();

    ThemeMode m_themeMode = ThemeMode::Light;
    bool m_showBookmarksBar = true;
    PageMode m_homePageMode = PageMode::Welcome;
    QString m_homePageCustomUrl = QStringLiteral("https://example.com");
    PageMode m_newTabMode = PageMode::Welcome;
    QString m_newTabCustomUrl = QStringLiteral("https://example.com");
    QString m_searchEngineId = QStringLiteral("ddg_html");
    QString m_customSearchTemplate = QStringLiteral("https://html.duckduckgo.com/html/?q=%s");
    JsEngine m_jsEngine = JsEngine::NexusJS;
    bool m_jsEnabled = true;
    bool m_autoLoadImages = true;
    bool m_hardwareAcceleration = true;
    int m_defaultZoom = 100;
    QList<Bookmark> m_bookmarks;
};

} // namespace NeoNexus

#endif // NEONEXUS_SETTINGS_H
