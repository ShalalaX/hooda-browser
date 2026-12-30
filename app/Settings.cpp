#include "Settings.h"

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
        { QStringLiteral("google"),   QStringLiteral("Google (requires modern JS)"),          QStringLiteral("https://www.google.com/search?q=%s") },
        { QStringLiteral("ddg"),      QStringLiteral("DuckDuckGo (JS)"),                      QStringLiteral("https://duckduckgo.com/?q=%s") },
        { QStringLiteral("brave"),    QStringLiteral("Brave Search (JS)"),                    QStringLiteral("https://search.brave.com/search?q=%s") },
        { QStringLiteral("custom"),   QStringLiteral("Custom..."),                            QString() }
    };
}

BrowserSettings::BrowserSettings(QObject *parent) : QObject(parent) {
    load();
}

void BrowserSettings::load() {
    QSettings s(QStringLiteral("NeoNexus"), QStringLiteral("Browser"));
    m_homePageMode = static_cast<PageMode>(s.value(QStringLiteral("startup/homePageMode"), 0).toInt());
    m_homePageCustomUrl = s.value(QStringLiteral("startup/homePageCustomUrl"), QStringLiteral("https://example.com")).toString();
    m_newTabMode = static_cast<PageMode>(s.value(QStringLiteral("tabs/newTabMode"), 0).toInt());
    m_newTabCustomUrl = s.value(QStringLiteral("tabs/newTabCustomUrl"), QStringLiteral("https://example.com")).toString();
    m_searchEngineId = s.value(QStringLiteral("search/engineId"), QStringLiteral("ddg_html")).toString();
    m_customSearchTemplate = s.value(QStringLiteral("search/customTemplate"), QStringLiteral("https://html.duckduckgo.com/html/?q=%s")).toString();
    m_jsEnabled = s.value(QStringLiteral("content/javascriptEnabled"), true).toBool();
    m_autoLoadImages = s.value(QStringLiteral("content/autoLoadImages"), true).toBool();
    m_defaultZoom = s.value(QStringLiteral("content/defaultZoom"), 100).toInt();
}

void BrowserSettings::save() {
    QSettings s(QStringLiteral("NeoNexus"), QStringLiteral("Browser"));
    s.setValue(QStringLiteral("startup/homePageMode"), static_cast<int>(m_homePageMode));
    s.setValue(QStringLiteral("startup/homePageCustomUrl"), m_homePageCustomUrl);
    s.setValue(QStringLiteral("tabs/newTabMode"), static_cast<int>(m_newTabMode));
    s.setValue(QStringLiteral("tabs/newTabCustomUrl"), m_newTabCustomUrl);
    s.setValue(QStringLiteral("search/engineId"), m_searchEngineId);
    s.setValue(QStringLiteral("search/customTemplate"), m_customSearchTemplate);
    s.setValue(QStringLiteral("content/javascriptEnabled"), m_jsEnabled);
    s.setValue(QStringLiteral("content/autoLoadImages"), m_autoLoadImages);
    s.setValue(QStringLiteral("content/defaultZoom"), m_defaultZoom);
    s.sync();
    Q_EMIT settingsChanged();
}

static QUrl resolveModeUrl(BrowserSettings::PageMode mode, const QString &custom) {
    switch (mode) {
    case BrowserSettings::PageMode::Blank:
        return QUrl(QStringLiteral("about:blank"));
    case BrowserSettings::PageMode::Custom: {
        QString c = custom.trimmed();
        if (c.isEmpty()) return QUrl(QStringLiteral("about:neonexus"));
        return QUrl::fromUserInput(c);
    }
    case BrowserSettings::PageMode::Welcome:
    default:
        return QUrl(QStringLiteral("about:neonexus"));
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

    // Built-in about: pages
    if (input.startsWith(QLatin1String("about:"), Qt::CaseInsensitive)) {
        return QUrl(input.toLower());
    }

    // Existing local file path
    if (QFileInfo::exists(input)) {
        return QUrl::fromLocalFile(QFileInfo(input).absoluteFilePath());
    }

    // Explicit scheme (http://, https://, file://, data:)
    static const QRegularExpression schemeRe(QStringLiteral("^[a-zA-Z][a-zA-Z0-9+.-]*://"));
    if (schemeRe.match(input).hasMatch() || input.startsWith(QLatin1String("data:"), Qt::CaseInsensitive)) {
        return QUrl(input);
    }

    // Hostname / IP / localhost without spaces
    if (!input.contains(QLatin1Char(' '))) {
        static const QRegularExpression hostRe(
            QStringLiteral("^(localhost(:\\d+)?(/.*)?|\\d{1,3}(\\.\\d{1,3}){3}(:\\d+)?(/.*)?|([a-zA-Z0-9-]+\\.)+[a-zA-Z]{2,}(:\\d+)?(/.*)?)$"));
        if (hostRe.match(input).hasMatch()) {
            return QUrl::fromUserInput(input);
        }
    }

    // Otherwise treat as a search query!
    QString tpl = activeSearchTemplate();
    const QString encoded = QString::fromLatin1(QUrl::toPercentEncoding(input));
    tpl.replace(QLatin1String("%s"), encoded);
    return QUrl(tpl);
}

void BrowserSettings::clearCookies() {
    if (auto *nam = KIO::TransferJob::networkManager()) {
        nam->setCookieJar(new QNetworkCookieJar(nam));
    }
}

} // namespace NeoNexus
