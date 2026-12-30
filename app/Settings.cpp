#include "Settings.h"

#include <NexusJSRuntime.h>
#include <kio/jobclasses.h>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkCookieJar>
#include <QRegularExpression>
#include <QSettings>

namespace NeoNexus {

BrowserSettings &BrowserSettings::instance() {
    static BrowserSettings s;
    return s;
}

QList<SearchEnginePreset> BrowserSettings::searchEnginePresets() {
    return {
        { QStringLiteral("ddg_html"), QStringLiteral("DuckDuckGo (Fast HTML — Recommended)"), QStringLiteral("https://html.duckduckgo.com/html/?q=%s") },
        { QStringLiteral("bing"),     QStringLiteral("Bing"),                                 QStringLiteral("https://www.bing.com/search?q=%s") },
        { QStringLiteral("wiki"),     QStringLiteral("Wikipedia"),                            QStringLiteral("https://en.wikipedia.org/w/index.php?search=%s") },
        { QStringLiteral("google"),   QStringLiteral("Google"),                               QStringLiteral("https://www.google.com/search?q=%s") },
        { QStringLiteral("ddg"),      QStringLiteral("DuckDuckGo (Full)"),                    QStringLiteral("https://duckduckgo.com/?q=%s") },
        { QStringLiteral("brave"),    QStringLiteral("Brave Search"),                         QStringLiteral("https://search.brave.com/search?q=%s") },
        { QStringLiteral("custom"),   QStringLiteral("Custom..."),                            QString() }
    };
}

BrowserSettings::BrowserSettings(QObject *parent) : QObject(parent) {
    load();
}

void BrowserSettings::syncEngineGlobals() {
    NeoNexus::JS::setNexusJSEnabled(m_jsEngine == JsEngine::NexusJS);
}

void BrowserSettings::load() {
    QSettings s(QStringLiteral("Hooda"), QStringLiteral("Browser"));
    m_themeMode = static_cast<ThemeMode>(s.value(QStringLiteral("appearance/themeMode"), static_cast<int>(ThemeMode::Light)).toInt());
    m_showBookmarksBar = s.value(QStringLiteral("appearance/showBookmarksBar"), true).toBool();
    m_homePageMode = static_cast<PageMode>(s.value(QStringLiteral("startup/homePageMode"), 0).toInt());
    m_homePageCustomUrl = s.value(QStringLiteral("startup/homePageCustomUrl"), QStringLiteral("https://example.com")).toString();
    m_newTabMode = static_cast<PageMode>(s.value(QStringLiteral("tabs/newTabMode"), 0).toInt());
    m_newTabCustomUrl = s.value(QStringLiteral("tabs/newTabCustomUrl"), QStringLiteral("https://example.com")).toString();
    m_searchEngineId = s.value(QStringLiteral("search/engineId"), QStringLiteral("ddg_html")).toString();
    m_customSearchTemplate = s.value(QStringLiteral("search/customTemplate"), QStringLiteral("https://html.duckduckgo.com/html/?q=%s")).toString();
    m_jsEngine = static_cast<JsEngine>(s.value(QStringLiteral("engine/jsEngine"), 0).toInt());
    m_hardwareAcceleration = s.value(QStringLiteral("engine/hardwareAcceleration"), true).toBool();
    m_jsEnabled = s.value(QStringLiteral("content/javascriptEnabled"), true).toBool();
    m_autoLoadImages = s.value(QStringLiteral("content/autoLoadImages"), true).toBool();
    m_defaultZoom = s.value(QStringLiteral("content/defaultZoom"), 100).toInt();

    m_bookmarks.clear();
    int count = s.beginReadArray(QStringLiteral("bookmarks"));
    for (int i = 0; i < count; ++i) {
        s.setArrayIndex(i);
        Bookmark bm;
        bm.title = s.value(QStringLiteral("title")).toString();
        bm.url = s.value(QStringLiteral("url")).toString();
        if (!bm.url.isEmpty()) m_bookmarks.append(bm);
    }
    s.endArray();

    if (m_bookmarks.isEmpty() && !s.contains(QStringLiteral("bookmarks/initialized"))) {
        m_bookmarks = {
            { QStringLiteral("DuckDuckGo"),  QStringLiteral("https://html.duckduckgo.com/html/") },
            { QStringLiteral("Wikipedia"),   QStringLiteral("https://en.wikipedia.org") },
            { QStringLiteral("Hacker News"), QStringLiteral("https://news.ycombinator.com") },
            { QStringLiteral("Bing"),        QStringLiteral("https://www.bing.com") },
            { QStringLiteral("Hooda GitHub"), QStringLiteral("https://github.com/ShalalaX/hooda-browser") }
        };
    }

    syncEngineGlobals();
}

void BrowserSettings::save() {
    QSettings s(QStringLiteral("Hooda"), QStringLiteral("Browser"));
    s.setValue(QStringLiteral("appearance/themeMode"), static_cast<int>(m_themeMode));
    s.setValue(QStringLiteral("appearance/showBookmarksBar"), m_showBookmarksBar);
    s.setValue(QStringLiteral("startup/homePageMode"), static_cast<int>(m_homePageMode));
    s.setValue(QStringLiteral("startup/homePageCustomUrl"), m_homePageCustomUrl);
    s.setValue(QStringLiteral("tabs/newTabMode"), static_cast<int>(m_newTabMode));
    s.setValue(QStringLiteral("tabs/newTabCustomUrl"), m_newTabCustomUrl);
    s.setValue(QStringLiteral("search/engineId"), m_searchEngineId);
    s.setValue(QStringLiteral("search/customTemplate"), m_customSearchTemplate);
    s.setValue(QStringLiteral("engine/jsEngine"), static_cast<int>(m_jsEngine));
    s.setValue(QStringLiteral("engine/hardwareAcceleration"), m_hardwareAcceleration);
    s.setValue(QStringLiteral("content/javascriptEnabled"), m_jsEnabled);
    s.setValue(QStringLiteral("content/autoLoadImages"), m_autoLoadImages);
    s.setValue(QStringLiteral("content/defaultZoom"), m_defaultZoom);

    s.setValue(QStringLiteral("bookmarks/initialized"), true);
    s.beginWriteArray(QStringLiteral("bookmarks"));
    for (int i = 0; i < m_bookmarks.size(); ++i) {
        s.setArrayIndex(i);
        s.setValue(QStringLiteral("title"), m_bookmarks[i].title);
        s.setValue(QStringLiteral("url"), m_bookmarks[i].url);
    }
    s.endArray();

    s.sync();
    syncEngineGlobals();
    Q_EMIT settingsChanged();
}

static QUrl resolveModeUrl(BrowserSettings::PageMode mode, const QString &custom) {
    switch (mode) {
    case BrowserSettings::PageMode::Blank:
        return QUrl(QStringLiteral("about:blank"));
    case BrowserSettings::PageMode::Custom: {
        QString c = custom.trimmed();
        if (c.isEmpty()) return QUrl(QStringLiteral("about:hooda"));
        return QUrl::fromUserInput(c);
    }
    case BrowserSettings::PageMode::Welcome:
    default:
        return QUrl(QStringLiteral("about:hooda"));
    }
}

QUrl BrowserSettings::resolvedHomeUrl() const {
    return resolveModeUrl(m_homePageMode, m_homePageCustomUrl);
}

QUrl BrowserSettings::resolvedNewTabUrl() const {
    return resolveModeUrl(m_newTabMode, m_newTabCustomUrl);
}

QString BrowserSettings::activeSearchEngineName() const {
    for (const auto &p : searchEnginePresets()) {
        if (p.id == m_searchEngineId) return p.name;
    }
    return QStringLiteral("Search");
}

QString BrowserSettings::activeSearchTemplate() const {
    if (m_searchEngineId == QLatin1String("custom")) {
        return m_customSearchTemplate.contains(QLatin1String("%s"))
                   ? m_customSearchTemplate
                   : QStringLiteral("https://html.duckduckgo.com/html/?q=%s");
    }
    for (const auto &p : searchEnginePresets()) {
        if (p.id == m_searchEngineId && !p.urlTemplate.isEmpty()) {
            return p.urlTemplate;
        }
    }
    return QStringLiteral("https://html.duckduckgo.com/html/?q=%s");
}

QUrl BrowserSettings::resolveAddressInput(const QString &rawInput) const {
    const QString input = rawInput.trimmed();
    if (input.isEmpty()) return QUrl();

    if (input.startsWith(QLatin1String("about:"), Qt::CaseInsensitive)) {
        return QUrl(input.toLower());
    }

    if (QFileInfo::exists(input)) {
        return QUrl::fromLocalFile(QFileInfo(input).absoluteFilePath());
    }

    static const QRegularExpression schemeRe(QStringLiteral("^[a-zA-Z][a-zA-Z0-9+.-]*://"));
    if (schemeRe.match(input).hasMatch() || input.startsWith(QLatin1String("data:"), Qt::CaseInsensitive)) {
        return QUrl(input);
    }

    if (!input.contains(QLatin1Char(' '))) {
        static const QRegularExpression hostRe(
            QStringLiteral("^(localhost(:\\d+)?(/.*)?|\\d{1,3}(\\.\\d{1,3}){3}(:\\d+)?(/.*)?|([a-zA-Z0-9-]+\\.)+[a-zA-Z]{2,}(:\\d+)?(/.*)?)$"));
        if (hostRe.match(input).hasMatch()) {
            // Default public domains to HTTPS; keep localhost / raw IPs on HTTP
            const bool isLocal = input.startsWith(QLatin1String("localhost"), Qt::CaseInsensitive) ||
                                 (input[0].isDigit());
            return QUrl((isLocal ? QStringLiteral("http://") : QStringLiteral("https://")) + input);
        }
    }

    QString tpl = activeSearchTemplate();
    const QString encoded = QString::fromLatin1(QUrl::toPercentEncoding(input));
    tpl.replace(QLatin1String("%s"), encoded);
    return QUrl(tpl);
}

bool BrowserSettings::isBookmarked(const QString &url) const {
    for (const auto &b : m_bookmarks) {
        if (b.url == url) return true;
    }
    return false;
}

void BrowserSettings::addBookmark(const QString &title, const QString &url) {
    if (url.isEmpty() || isBookmarked(url)) return;
    Bookmark bm;
    bm.title = title.trimmed().isEmpty() ? url : title.trimmed().left(40);
    bm.url = url;
    m_bookmarks.append(bm);
    save();
    Q_EMIT bookmarksChanged();
}

void BrowserSettings::removeBookmark(const QString &url) {
    for (int i = m_bookmarks.size() - 1; i >= 0; --i) {
        if (m_bookmarks[i].url == url) {
            m_bookmarks.removeAt(i);
        }
    }
    save();
    Q_EMIT bookmarksChanged();
}

void BrowserSettings::clearCookies() {
    if (auto *nam = KIO::TransferJob::networkManager()) {
        nam->setCookieJar(new QNetworkCookieJar(nam));
    }
}

void BrowserSettings::clearLocalStorage() {
    QSettings s(QStringLiteral("NeoNexus"), QStringLiteral("LocalStorage"));
    s.clear();
    s.sync();
}

} // namespace NeoNexus
