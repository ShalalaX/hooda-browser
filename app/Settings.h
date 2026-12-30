#ifndef NEONEXUS_SETTINGS_H
#define NEONEXUS_SETTINGS_H

#include <QObject>
#include <QString>
#include <QUrl>
#include <QList>

namespace NeoNexus {

struct SearchEnginePreset {
    QString id;
    QString name;
    QString urlTemplate; // uses %s for encoded query
};

class BrowserSettings : public QObject {
    Q_OBJECT
public:
    enum class PageMode {
        Welcome = 0,
        Blank = 1,
        Custom = 2
    };

    static BrowserSettings &instance();
    static QList<SearchEnginePreset> searchEnginePresets();

    void load();
    void save();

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
    bool javascriptEnabled() const { return m_jsEnabled; }
    void setJavascriptEnabled(bool b) { m_jsEnabled = b; }
    bool autoLoadImages() const { return m_autoLoadImages; }
    void setAutoLoadImages(bool b) { m_autoLoadImages = b; }
    int defaultZoomPercent() const { return m_defaultZoom; }
    void setDefaultZoomPercent(int z) { m_defaultZoom = z; }

    void clearCookies();

Q_SIGNALS:
    void settingsChanged();

private:
    explicit BrowserSettings(QObject *parent = nullptr);

    PageMode m_homePageMode = PageMode::Welcome;
    QString m_homePageCustomUrl = QStringLiteral("https://example.com");
    PageMode m_newTabMode = PageMode::Welcome;
    QString m_newTabCustomUrl = QStringLiteral("https://example.com");
    QString m_searchEngineId = QStringLiteral("ddg_html");
    QString m_customSearchTemplate = QStringLiteral("https://html.duckduckgo.com/html/?q=%s");
    bool m_jsEnabled = true;
    bool m_autoLoadImages = true;
    int m_defaultZoom = 100;
};

} // namespace NeoNexus

#endif // NEONEXUS_SETTINGS_H
