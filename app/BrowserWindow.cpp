#include "BrowserWindow.h"
#include "Settings.h"
#include "SettingsPage.h"

#include <ExtensionManager.h>
#include <NexusJSRuntime.h>
#include <ecma/kjs_proxy.h>
#include <khtml_part.h>
#include <khtmlview.h>
#include <dom/html_document.h>
#include <dom/dom_element.h>

#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPalette>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QStatusBar>
#include <QStyleHints>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>

namespace NeoNexus {

static QString welcomeHtml() {
    auto &cfg = BrowserSettings::instance();
    const QString engineBadge = (cfg.jsEngine() == BrowserSettings::JsEngine::NexusJS)
        ? QStringLiteral("NEXUSJS · ES2023+")
        : QStringLiteral("LEGACY KJS · ES5");

    return QStringLiteral(R"HTML(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<title>Hooda — Dashboard</title>
<style>
body {
    margin: 0;
    padding: 36px 24px;
    font-family: -apple-system, BlinkMacSystemFont, Helvetica, Arial, sans-serif;
    background-color: #0b1120;
    color: #e2e8f0;
    line-height: 1.55;
}
.wrap {
    max-width: 820px;
    margin: 0 auto;
}
.hero {
    background-color: #131c31;
    border: 1px solid #24324d;
    padding: 30px 32px;
    margin-bottom: 18px;
}
.badges {
    margin-bottom: 14px;
}
.badge {
    display: inline-block;
    background-color: #0ea5e9;
    color: #082f49;
    padding: 4px 10px;
    font-size: 11px;
    font-weight: bold;
    letter-spacing: 0.4px;
    margin-right: 6px;
}
.badge.alt {
    background-color: #1e293b;
    color: #7dd3fc;
    border: 1px solid #334155;
}
h1 {
    margin: 0 0 8px 0;
    color: #f8fafc;
    font-size: 30px;
}
.lead {
    color: #94a3b8;
    margin: 0 0 22px 0;
    font-size: 15px;
}
.search-panel {
    background-color: #0b1120;
    border: 1px solid #24324d;
    padding: 14px 16px;
    margin-bottom: 18px;
}
.search-panel input[type="text"] {
    width: 74%;
    padding: 9px 12px;
    font-size: 15px;
    background-color: #ffffff;
    color: #0f172a;
    border: 1px solid #cbd5e1;
}
.search-panel input[type="submit"] {
    padding: 9px 18px;
    font-size: 14px;
    font-weight: bold;
    background-color: #0ea5e9;
    color: #ffffff;
    border: 1px solid #0284c7;
    cursor: pointer;
}
.quick-links {
    margin-top: 10px;
    font-size: 13px;
}
.quick-links a {
    display: inline-block;
    background-color: #1e293b;
    border: 1px solid #334155;
    color: #7dd3fc;
    padding: 6px 12px;
    margin-right: 8px;
    margin-top: 6px;
    text-decoration: none;
}
.quick-links a:hover {
    background-color: #27354d;
}
.card {
    background-color: #131c31;
    border: 1px solid #24324d;
    padding: 22px 26px;
    margin-bottom: 18px;
}
.card h2 {
    margin: 0 0 12px 0;
    font-size: 17px;
    color: #38bdf8;
}
table.grid {
    width: 100%;
    border-collapse: collapse;
}
table.grid th, table.grid td {
    border: 1px solid #24324d;
    padding: 9px 12px;
    text-align: left;
    font-size: 13px;
}
table.grid th {
    background-color: #0b1120;
    color: #7dd3fc;
}
#js-status {
    margin-top: 14px;
    padding: 12px 14px;
    background-color: #064e3b;
    border: 1px solid #10b981;
    color: #a7f3d0;
    font-size: 13px;
    font-weight: bold;
}
.interactive-row {
    margin-top: 12px;
}
.interactive-row button {
    padding: 7px 14px;
    font-size: 13px;
    background-color: #1e293b;
    color: #f8fafc;
    border: 1px solid #475569;
    cursor: pointer;
}
</style>
</head>
<body>
<div class="wrap">
    <div class="hero">
        <div class="badges">
            <span class="badge">HOODA 0.3</span>
            <span class="badge alt">KHTML · QT 6</span>
            <span class="badge alt">%1</span>
            <span class="badge alt">CSS GRID · FLEXBOX · VAR() · CALC()</span>
            <span class="badge alt">WEBEXTENSIONS MV2/MV3</span>
        </div>
        <h1>Hooda Browser</h1>
        <p class="lead">Fast, independent open-source C++17 browser continuing KHTML with modern CSS layout and ES2023+ JavaScript (QuickJS-ng).</p>
        <div class="search-panel">
            <form action="https://html.duckduckgo.com/html/" method="get">
                <input type="text" name="q" placeholder="Search the web with DuckDuckGo..." />
                <input type="submit" value="Search" />
            </form>
            <div class="quick-links">
                <a href="https://html.duckduckgo.com/html/">DuckDuckGo</a>
                <a href="https://en.wikipedia.org">Wikipedia</a>
                <a href="https://news.ycombinator.com">Hacker News</a>
                <a href="https://www.bing.com">Bing</a>
                <a href="https://github.com/ShalalaX/neo-nexus">GitHub Repo</a>
            </div>
        </div>
        <div id="js-status">Checking NexusJS ES2023+ runtime...</div>
        <div class="interactive-row">
            <button id="demo-btn" type="button">Test Live ES2023+ Event Listener (0 clicks)</button>
        </div>
    </div>

    <div class="card">
        <h2>Engine Subsystems</h2>
        <table class="grid">
            <tr><th>Subsystem</th><th>Implementation</th><th>Status</th></tr>
            <tr><td>Layout &amp; Rendering</td><td>NexusCore (KHTML C++17 / Qt 6)</td><td>Active</td></tr>
            <tr><td>JavaScript Runtime</td><td>NexusJS (QuickJS-ng ES2023+ / ES2024)</td><td>Active</td></tr>
            <tr><td>Networking &amp; Fetch</td><td>Qt 6 QNetworkAccessManager + TLS</td><td>Active</td></tr>
            <tr><td>Developer Tools</td><td>Live JS Console REPL + Source Inspector (Cmd+Opt+I)</td><td>Active</td></tr>
        </table>
    </div>
</div>
<script>
(async () => {
    const features = [];
    const arrow = (a, b) => a + b;
    if (arrow(20, 22) === 42) features.push('ES6 Arrows');
    const [x, ...rest] = [1, 2, 3];
    if (x === 1 && rest.length === 2) features.push('Destructuring');
    const map = new Map([['engine', 'NexusJS']]);
    if (map.get('engine') === 'NexusJS') features.push('Map/Set');
    const val = await Promise.resolve('async/await');
    if (val === 'async/await') features.push('Promises & async/await');
    const uuid = (typeof crypto !== 'undefined' && crypto.randomUUID) ? crypto.randomUUID().slice(0, 8) : 'n/a';
    const el = document.getElementById('js-status');
    if (el) {
        el.textContent = `NexusJS Active (${features.join(' · ')}) · Session ${uuid}`;
    }
    let clicks = 0;
    const btn = document.getElementById('demo-btn');
    if (btn) {
        btn.addEventListener('click', () => {
            clicks += 1;
            btn.textContent = `Live NexusJS Clicks: ${clicks}`;
            console.log(`Dashboard button clicked (${clicks})`);
        });
    }
    console.info('Hooda dashboard initialized with NexusJS ES2023+');
})();
</script>
</body>
</html>
)HTML").arg(engineBadge);
}

static QString buildThemeStylesheet(bool dark) {
    if (dark) {
        return QStringLiteral(R"QSS(
QMainWindow, QWidget#ChromeRoot {
    background-color: #0b1120;
    color: #e2e8f0;
}
QWidget#NavBar {
    background-color: #111827;
    border-bottom: 1px solid #1f2937;
}
QWidget#BookmarksBar {
    background-color: #0f172a;
    border-bottom: 1px solid #1e293b;
}
QPushButton#NavBtn {
    background-color: transparent;
    color: #cbd5e1;
    border: none;
    border-radius: 14px;
    font-size: 15px;
    min-width: 28px;
    min-height: 28px;
    padding: 0 6px;
}
QPushButton#NavBtn:hover {
    background-color: #1f2937;
    color: #ffffff;
}
QPushButton#NavBtn:disabled {
    color: #475569;
}
QPushButton#ActionBtn {
    background-color: #1e293b;
    color: #e2e8f0;
    border: 1px solid #334155;
    border-radius: 14px;
    font-size: 12px;
    font-weight: 600;
    padding: 4px 12px;
}
QPushButton#ActionBtn:hover {
    background-color: #334155;
    color: #ffffff;
}
QFrame#Omnibox {
    background-color: #1e293b;
    border: 1px solid #334155;
    border-radius: 16px;
}
QFrame#Omnibox:focus-within {
    border: 1px solid #38bdf8;
    background-color: #0f172a;
}
QLineEdit#UrlInput {
    background-color: transparent;
    color: #f8fafc;
    border: none;
    font-size: 13px;
    padding: 4px 4px;
    selection-background-color: #0284c7;
}
QLabel#ProtoBadge {
    color: #38bdf8;
    font-size: 12px;
    padding-left: 8px;
    padding-right: 4px;
}
QPushButton#BookmarkStar {
    background-color: transparent;
    color: #94a3b8;
    border: none;
    font-size: 15px;
    padding: 0 8px 0 4px;
}
QPushButton#BookmarkStar:hover {
    color: #fbbf24;
}
QPushButton#BookmarkPill {
    background-color: transparent;
    color: #cbd5e1;
    border: none;
    border-radius: 10px;
    padding: 3px 10px;
    font-size: 12px;
}
QPushButton#BookmarkPill:hover {
    background-color: #1e293b;
    color: #ffffff;
}
QTabWidget#BrowserTabs::pane {
    border: none;
    background-color: #0b1120;
}
QTabWidget#BrowserTabs > QTabBar {
    background-color: #0b1120;
}
QTabWidget#BrowserTabs > QTabBar::tab {
    background-color: #111827;
    color: #94a3b8;
    border: 1px solid #1e293b;
    border-bottom: none;
    border-top-left-radius: 8px;
    border-top-right-radius: 8px;
    padding: 7px 14px;
    margin-top: 4px;
    margin-left: 4px;
    min-width: 110px;
    max-width: 220px;
}
QTabWidget#BrowserTabs > QTabBar::tab:selected {
    background-color: #1e293b;
    color: #f8fafc;
    border-color: #334155;
    font-weight: 600;
}
QTabWidget#BrowserTabs > QTabBar::tab:hover:!selected {
    background-color: #172033;
    color: #e2e8f0;
}
QPushButton#NewTabCornerBtn {
    background-color: #1e293b;
    color: #e2e8f0;
    border: 1px solid #334155;
    border-radius: 12px;
    min-width: 24px;
    min-height: 24px;
    margin: 4px 8px;
    font-weight: bold;
}
QPushButton#NewTabCornerBtn:hover {
    background-color: #0284c7;
    color: #ffffff;
}
QStatusBar {
    background-color: #0f172a;
    color: #94a3b8;
    border-top: 1px solid #1e293b;
    font-size: 11px;
}
QDockWidget {
    color: #e2e8f0;
}
QDockWidget::title {
    background-color: #111827;
    padding: 6px 10px;
    border-top: 1px solid #1f2937;
    font-weight: 600;
}
QPlainTextEdit#ConsoleOutput, QPlainTextEdit#SourceView {
    background-color: #0b1120;
    color: #e2e8f0;
    border: none;
    font-family: Menlo, Monaco, monospace;
    font-size: 12px;
}
QLineEdit#ConsoleInput {
    background-color: #111827;
    color: #38bdf8;
    border: none;
    border-top: 1px solid #1f2937;
    padding: 7px 10px;
    font-family: Menlo, Monaco, monospace;
    font-size: 12px;
}
/* Keep web page canvases light by default unless page CSS overrides */
KHTMLView {
    background-color: #ffffff;
}
/* Modern Settings Page */
QWidget#SettingsPageRoot, QStackedWidget#SettingsContent, QWidget#SettingsSectionBody, QWidget#SettingsPageRoot QScrollArea, QWidget#SettingsPageRoot QScrollArea > QWidget > QWidget {
    background-color: #0b1120;
    color: #e2e8f0;
}
QWidget#SettingsPageRoot QLabel, QWidget#SettingsPageRoot QCheckBox {
    color: #e2e8f0;
    background-color: transparent;
}
QFrame#SettingsSidebar {
    background-color: #111827;
    border-right: 1px solid #1e293b;
}
QLabel#SettingsBrand {
    font-size: 20px;
    font-weight: 700;
    color: #38bdf8;
}
QLabel#SettingsBrandSub {
    font-size: 11px;
    color: #64748b;
}
QListWidget#SettingsNavList {
    background-color: transparent;
    color: #cbd5e1;
    outline: none;
    font-size: 13px;
}
QListWidget#SettingsNavList::item {
    padding: 9px 10px;
    border-radius: 8px;
    margin: 2px 0;
}
QListWidget#SettingsNavList::item:selected {
    background-color: #1e293b;
    color: #38bdf8;
    font-weight: 600;
}
QListWidget#SettingsNavList::item:hover:!selected {
    background-color: #172033;
}
QLabel#SavedToast {
    background-color: #064e3b;
    color: #a7f3d0;
    border: 1px solid #10b981;
    border-radius: 8px;
    padding: 6px 10px;
    font-size: 12px;
    font-weight: 600;
}
QLabel#SectionHeading {
    font-size: 24px;
    font-weight: 700;
    color: #f8fafc;
}
QFrame#SettingsCard {
    background-color: #131c31;
    border: 1px solid #24324d;
    border-radius: 12px;
}
QLabel#CardTitle {
    font-size: 15px;
    font-weight: 600;
    color: #f1f5f9;
}
QLabel#CardSubtitle {
    font-size: 12px;
    color: #94a3b8;
}
QWidget#SettingsPageRoot QComboBox, QWidget#SettingsPageRoot QLineEdit {
    background-color: #0b1120;
    color: #f8fafc;
    border: 1px solid #334155;
    border-radius: 6px;
    padding: 6px 10px;
}
QWidget#SettingsPageRoot QPushButton {
    background-color: #0284c7;
    color: #ffffff;
    border: none;
    border-radius: 6px;
    padding: 7px 14px;
    font-weight: 600;
}
QWidget#SettingsPageRoot QPushButton:hover {
    background-color: #0ea5e9;
}
QWidget#SettingsPageRoot QPushButton#DangerButton {
    background-color: #991b1b;
}
QWidget#SettingsPageRoot QPushButton#DangerButton:hover {
    background-color: #dc2626;
}
QWidget#SettingsPageRoot QPushButton#SecondaryButton {
    background-color: #334155;
}
QWidget#SettingsPageRoot QPushButton#SecondaryButton:hover {
    background-color: #475569;
}
QWidget#SettingsPageRoot QListWidget {
    background-color: #0b1120;
    color: #e2e8f0;
    border: 1px solid #24324d;
    border-radius: 8px;
}
)QSS");
    }

    // Crisp Light Theme
    return QStringLiteral(R"QSS(
QMainWindow, QWidget#ChromeRoot {
    background-color: #f1f5f9;
    color: #0f172a;
}
QWidget#NavBar {
    background-color: #ffffff;
    border-bottom: 1px solid #e2e8f0;
}
QWidget#BookmarksBar {
    background-color: #f8fafc;
    border-bottom: 1px solid #e2e8f0;
}
QPushButton#NavBtn {
    background-color: transparent;
    color: #334155;
    border: none;
    border-radius: 14px;
    font-size: 15px;
    min-width: 28px;
    min-height: 28px;
    padding: 0 6px;
}
QPushButton#NavBtn:hover {
    background-color: #e2e8f0;
    color: #0f172a;
}
QPushButton#NavBtn:disabled {
    color: #cbd5e1;
}
QPushButton#ActionBtn {
    background-color: #f1f5f9;
    color: #0f172a;
    border: 1px solid #cbd5e1;
    border-radius: 14px;
    font-size: 12px;
    font-weight: 600;
    padding: 4px 12px;
}
QPushButton#ActionBtn:hover {
    background-color: #e2e8f0;
}
QFrame#Omnibox {
    background-color: #f1f5f9;
    border: 1px solid #cbd5e1;
    border-radius: 16px;
}
QFrame#Omnibox:focus-within {
    border: 1px solid #0284c7;
    background-color: #ffffff;
}
QLineEdit#UrlInput {
    background-color: transparent;
    color: #0f172a;
    border: none;
    font-size: 13px;
    padding: 4px 4px;
}
QLabel#ProtoBadge {
    color: #0284c7;
    font-size: 12px;
    padding-left: 8px;
    padding-right: 4px;
}
QPushButton#BookmarkStar {
    background-color: transparent;
    color: #64748b;
    border: none;
    font-size: 15px;
    padding: 0 8px 0 4px;
}
QPushButton#BookmarkStar:hover {
    color: #d97706;
}
QPushButton#BookmarkPill {
    background-color: transparent;
    color: #334155;
    border: none;
    border-radius: 10px;
    padding: 3px 10px;
    font-size: 12px;
}
QPushButton#BookmarkPill:hover {
    background-color: #e2e8f0;
}
QTabWidget#BrowserTabs::pane {
    border: none;
    background-color: #ffffff;
}
QTabWidget#BrowserTabs > QTabBar {
    background-color: #e2e8f0;
}
QTabWidget#BrowserTabs > QTabBar::tab {
    background-color: #e2e8f0;
    color: #475569;
    border: 1px solid #cbd5e1;
    border-bottom: none;
    border-top-left-radius: 8px;
    border-top-right-radius: 8px;
    padding: 7px 14px;
    margin-top: 4px;
    margin-left: 4px;
    min-width: 110px;
    max-width: 220px;
}
QTabWidget#BrowserTabs > QTabBar::tab:selected {
    background-color: #ffffff;
    color: #0f172a;
    font-weight: 600;
}
QPushButton#NewTabCornerBtn {
    background-color: #ffffff;
    color: #0f172a;
    border: 1px solid #cbd5e1;
    border-radius: 12px;
    min-width: 24px;
    min-height: 24px;
    margin: 4px 8px;
    font-weight: bold;
}
QPushButton#NewTabCornerBtn:hover {
    background-color: #0284c7;
    color: #ffffff;
}
QStatusBar {
    background-color: #f8fafc;
    color: #475569;
    border-top: 1px solid #e2e8f0;
    font-size: 11px;
}
QPlainTextEdit#ConsoleOutput, QPlainTextEdit#SourceView {
    background-color: #ffffff;
    color: #0f172a;
    border: none;
    font-family: Menlo, Monaco, monospace;
    font-size: 12px;
}
QLineEdit#ConsoleInput {
    background-color: #f8fafc;
    color: #0284c7;
    border: none;
    border-top: 1px solid #e2e8f0;
    padding: 7px 10px;
    font-family: Menlo, Monaco, monospace;
    font-size: 12px;
}
KHTMLView {
    background-color: #ffffff;
}
QWidget#SettingsPageRoot, QStackedWidget#SettingsContent, QWidget#SettingsSectionBody, QWidget#SettingsPageRoot QScrollArea, QWidget#SettingsPageRoot QScrollArea > QWidget > QWidget {
    background-color: #f8fafc;
    color: #0f172a;
}
QWidget#SettingsPageRoot QLabel, QWidget#SettingsPageRoot QCheckBox {
    color: #0f172a;
    background-color: transparent;
}
QFrame#SettingsSidebar {
    background-color: #ffffff;
    border-right: 1px solid #e2e8f0;
}
QLabel#SettingsBrand {
    font-size: 20px;
    font-weight: 700;
    color: #0284c7;
}
QLabel#SettingsBrandSub {
    font-size: 11px;
    color: #64748b;
}
QListWidget#SettingsNavList {
    background-color: transparent;
    color: #334155;
    outline: none;
    font-size: 13px;
}
QListWidget#SettingsNavList::item {
    padding: 9px 10px;
    border-radius: 8px;
    margin: 2px 0;
}
QListWidget#SettingsNavList::item:selected {
    background-color: #e0f2fe;
    color: #0369a1;
    font-weight: 600;
}
QLabel#SavedToast {
    background-color: #dcfce7;
    color: #166534;
    border: 1px solid #86efac;
    border-radius: 8px;
    padding: 6px 10px;
    font-size: 12px;
    font-weight: 600;
}
QLabel#SectionHeading {
    font-size: 24px;
    font-weight: 700;
    color: #0f172a;
}
QFrame#SettingsCard {
    background-color: #ffffff;
    border: 1px solid #e2e8f0;
    border-radius: 12px;
}
QLabel#CardTitle {
    font-size: 15px;
    font-weight: 600;
    color: #0f172a;
}
QLabel#CardSubtitle {
    font-size: 12px;
    color: #64748b;
}
QWidget#SettingsPageRoot QComboBox, QWidget#SettingsPageRoot QLineEdit {
    background-color: #ffffff;
    color: #0f172a;
    border: 1px solid #cbd5e1;
    border-radius: 6px;
    padding: 6px 10px;
}
QWidget#SettingsPageRoot QPushButton {
    background-color: #0284c7;
    color: #ffffff;
    border: none;
    border-radius: 6px;
    padding: 7px 14px;
    font-weight: 600;
}
QWidget#SettingsPageRoot QPushButton#DangerButton {
    background-color: #dc2626;
}
QWidget#SettingsPageRoot QPushButton#SecondaryButton {
    background-color: #64748b;
}
)QSS");
}

BrowserWindow::BrowserWindow(const QUrl &initialUrl, QWidget *parent) : QMainWindow(parent) {
    setupUi();
    setupMenus();
    applyTheme();

    connect(&BrowserSettings::instance(), &BrowserSettings::settingsChanged,
            this, &BrowserWindow::applySettingsToTabs);
    connect(&BrowserSettings::instance(), &BrowserSettings::bookmarksChanged,
            this, &BrowserWindow::rebuildBookmarksBar);
    connect(&Hooda::ExtensionManager::instance(), &Hooda::ExtensionManager::extensionsChanged,
            this, &BrowserWindow::rebuildExtensionsBar);

    Hooda::ExtensionManager::instance().setTabCallbacks(
        [this]() -> QJsonArray {
            QJsonArray arr;
            const int cur = m_tabs ? m_tabs->currentIndex() : -1;
            for (int i = 0; i < m_entries.size(); ++i) {
                QJsonObject t;
                t.insert(QStringLiteral("id"), i + 1);
                t.insert(QStringLiteral("index"), i);
                t.insert(QStringLiteral("active"), i == cur);
                t.insert(QStringLiteral("title"), m_tabs ? m_tabs->tabText(i) : QString());
                QString urlStr;
                if (m_entries[i].part) {
                    urlStr = m_entries[i].part->url().toString();
                } else if (m_entries[i].settingsPage) {
                    urlStr = QStringLiteral("about:settings");
                }
                t.insert(QStringLiteral("url"), urlStr);
                arr.append(t);
            }
            return arr;
        },
        [this](const QString &urlStr) {
            createTab(BrowserSettings::instance().resolveAddressInput(urlStr));
        }
    );
    rebuildExtensionsBar();
    connect(&NeoNexus::JS::ConsoleHub::instance(), &NeoNexus::JS::ConsoleHub::messageLogged,
            this, [this](KHTMLPart *senderPart, const QString &level, const QString &msg) {
        if (!senderPart || senderPart == currentPart()) {
            appendConsoleLine(level, msg);
        }
    });

    const QUrl startUrl = (initialUrl.isValid() && !initialUrl.isEmpty())
        ? initialUrl
        : BrowserSettings::instance().resolvedHomeUrl();

    if (startUrl.toString() == QLatin1String("about:settings")) {
        openSettingsTab();
    } else {
        createTab(startUrl);
    }
}

void BrowserWindow::setupUi() {
    setWindowTitle(QStringLiteral("Hooda"));
    resize(1240, 840);

    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("ChromeRoot"));
    auto *rootLay = new QVBoxLayout(central);
    rootLay->setContentsMargins(0, 0, 0, 0);
    rootLay->setSpacing(0);

    // 1. Sleek Navigation Bar
    m_navBar = new QWidget(central);
    m_navBar->setObjectName(QStringLiteral("NavBar"));
    auto *navLay = new QHBoxLayout(m_navBar);
    navLay->setContentsMargins(10, 7, 10, 7);
    navLay->setSpacing(6);

    m_backBtn = new QPushButton(QStringLiteral("←"), m_navBar);
    m_forwardBtn = new QPushButton(QStringLiteral("→"), m_navBar);
    m_reloadBtn = new QPushButton(QStringLiteral("↻"), m_navBar);
    m_homeBtn = new QPushButton(QStringLiteral("⌂"), m_navBar);
    for (auto *b : { m_backBtn, m_forwardBtn, m_reloadBtn, m_homeBtn }) {
        b->setObjectName(QStringLiteral("NavBtn"));
        b->setCursor(Qt::PointingHandCursor);
        navLay->addWidget(b);
    }
    m_backBtn->setToolTip(QStringLiteral("Back (Cmd+[)"));
    m_forwardBtn->setToolTip(QStringLiteral("Forward (Cmd+])"));
    m_reloadBtn->setToolTip(QStringLiteral("Reload (Cmd+R)"));
    m_homeBtn->setToolTip(QStringLiteral("Home"));

    connect(m_backBtn, &QPushButton::clicked, this, &BrowserWindow::onBack);
    connect(m_forwardBtn, &QPushButton::clicked, this, &BrowserWindow::onForward);
    connect(m_reloadBtn, &QPushButton::clicked, this, &BrowserWindow::onReload);
    connect(m_homeBtn, &QPushButton::clicked, this, &BrowserWindow::onHome);

    // Pill Omnibox
    auto *omnibox = new QFrame(m_navBar);
    omnibox->setObjectName(QStringLiteral("Omnibox"));
    auto *omniLay = new QHBoxLayout(omnibox);
    omniLay->setContentsMargins(4, 2, 4, 2);
    omniLay->setSpacing(2);

    m_protoBadge = new QLabel(QStringLiteral("⚡"), omnibox);
    m_protoBadge->setObjectName(QStringLiteral("ProtoBadge"));
    omniLay->addWidget(m_protoBadge);

    m_urlBar = new QLineEdit(omnibox);
    m_urlBar->setObjectName(QStringLiteral("UrlInput"));
    m_urlBar->setClearButtonEnabled(true);
    updateUrlPlaceholder();
    connect(m_urlBar, &QLineEdit::returnPressed, this, &BrowserWindow::onAddressEntered);
    omniLay->addWidget(m_urlBar, 1);

    m_bookmarkBtn = new QPushButton(QStringLiteral("☆"), omnibox);
    m_bookmarkBtn->setObjectName(QStringLiteral("BookmarkStar"));
    m_bookmarkBtn->setToolTip(QStringLiteral("Bookmark this page"));
    m_bookmarkBtn->setCursor(Qt::PointingHandCursor);
    connect(m_bookmarkBtn, &QPushButton::clicked, this, &BrowserWindow::onToggleBookmark);
    omniLay->addWidget(m_bookmarkBtn);

    navLay->addWidget(omnibox, 1);

    m_extensionsBar = new QWidget(m_navBar);
    auto *extLay = new QHBoxLayout(m_extensionsBar);
    extLay->setContentsMargins(0, 0, 0, 0);
    extLay->setSpacing(4);
    navLay->addWidget(m_extensionsBar);

    m_devToolsBtn = new QPushButton(QStringLiteral(">_ DevTools"), m_navBar);
    m_devToolsBtn->setObjectName(QStringLiteral("ActionBtn"));
    m_devToolsBtn->setToolTip(QStringLiteral("Toggle NexusJS Console & Source Inspector (Cmd+Option+I)"));
    m_devToolsBtn->setCursor(Qt::PointingHandCursor);
    connect(m_devToolsBtn, &QPushButton::clicked, this, &BrowserWindow::onToggleDevTools);
    navLay->addWidget(m_devToolsBtn);

    m_settingsBtn = new QPushButton(QStringLiteral("⚙ Settings"), m_navBar);
    m_settingsBtn->setObjectName(QStringLiteral("ActionBtn"));
    m_settingsBtn->setToolTip(QStringLiteral("Open Settings (Cmd+,)"));
    m_settingsBtn->setCursor(Qt::PointingHandCursor);
    connect(m_settingsBtn, &QPushButton::clicked, this, &BrowserWindow::onOpenSettings);
    navLay->addWidget(m_settingsBtn);

    // 2. Bookmarks Bar
    m_bookmarksBar = new QWidget(central);
    m_bookmarksBar->setObjectName(QStringLiteral("BookmarksBar"));
    auto *bmLay = new QHBoxLayout(m_bookmarksBar);
    bmLay->setContentsMargins(12, 4, 12, 4);
    bmLay->setSpacing(4);
    rebuildBookmarksBar();

    // 3. Tabs
    m_tabs = new QTabWidget(central);
    m_tabs->setObjectName(QStringLiteral("BrowserTabs"));
    m_tabs->setTabsClosable(true);
    m_tabs->setMovable(false);
    m_tabs->setDocumentMode(true);
    auto *newTabBtn = new QPushButton(QStringLiteral("+"), m_tabs);
    newTabBtn->setObjectName(QStringLiteral("NewTabCornerBtn"));
    newTabBtn->setToolTip(QStringLiteral("New Tab (Cmd+T)"));
    newTabBtn->setCursor(Qt::PointingHandCursor);
    connect(newTabBtn, &QPushButton::clicked, this, [this]() {
        createTab(BrowserSettings::instance().resolvedNewTabUrl());
    });
    m_tabs->setCornerWidget(newTabBtn, Qt::TopRightCorner);
    connect(m_tabs, &QTabWidget::currentChanged, this, &BrowserWindow::onTabChanged);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &BrowserWindow::onTabCloseRequested);

    rootLay->addWidget(m_navBar);
    rootLay->addWidget(m_bookmarksBar);
    rootLay->addWidget(m_tabs, 1);
    setCentralWidget(central);

    // Status bar & Progress
    m_progress = new QProgressBar(this);
    m_progress->setMaximumWidth(140);
    m_progress->setMaximumHeight(12);
    m_progress->setTextVisible(false);
    m_progress->setRange(0, 100);
    m_progress->setVisible(false);
    statusBar()->addPermanentWidget(m_progress);
    statusBar()->showMessage(QStringLiteral("Hooda 0.3 · CSS Grid / Flexbox / Visual Pack · WebExtensions · NexusJS ES2023+ ready"));

    // DevTools Drawer (Console REPL + Page Source)
    m_devToolsDock = new QDockWidget(QStringLiteral("Hooda DevTools"), this);
    m_devToolsTabs = new QTabWidget(m_devToolsDock);

    auto *consoleTab = new QWidget(m_devToolsTabs);
    auto *conLay = new QVBoxLayout(consoleTab);
    conLay->setContentsMargins(0, 0, 0, 0);
    conLay->setSpacing(0);
    m_consoleOutput = new QPlainTextEdit(consoleTab);
    m_consoleOutput->setObjectName(QStringLiteral("ConsoleOutput"));
    m_consoleOutput->setReadOnly(true);
    m_consoleOutput->setPlaceholderText(QStringLiteral("NexusJS ES2023+ console output appears here..."));
    m_consoleInput = new QLineEdit(consoleTab);
    m_consoleInput->setObjectName(QStringLiteral("ConsoleInput"));
    m_consoleInput->setPlaceholderText(QStringLiteral("> Evaluate modern JavaScript (ES2023+) in active tab..."));
    connect(m_consoleInput, &QLineEdit::returnPressed, this, &BrowserWindow::onConsoleCommand);
    conLay->addWidget(m_consoleOutput, 1);
    conLay->addWidget(m_consoleInput);
    m_devToolsTabs->addTab(consoleTab, QStringLiteral("Console (NexusJS)"));

    m_sourceView = new QPlainTextEdit(m_devToolsTabs);
    m_sourceView->setObjectName(QStringLiteral("SourceView"));
    m_sourceView->setReadOnly(true);
    m_devToolsTabs->addTab(m_sourceView, QStringLiteral("DOM / Source"));

    m_devToolsDock->setWidget(m_devToolsTabs);
    addDockWidget(Qt::BottomDockWidgetArea, m_devToolsDock);
    m_devToolsDock->hide();
}

void BrowserWindow::setupMenus() {
    auto *fileMenu = menuBar()->addMenu(QStringLiteral("&File"));
    auto *newTabAct = fileMenu->addAction(QStringLiteral("New Tab"), this, [this]() {
        createTab(BrowserSettings::instance().resolvedNewTabUrl());
    });
    newTabAct->setShortcut(QKeySequence::AddTab);

    auto *closeTabAct = fileMenu->addAction(QStringLiteral("Close Tab"), this, [this]() {
        onTabCloseRequested(m_tabs->currentIndex());
    });
    closeTabAct->setShortcut(QKeySequence::Close);

    auto *focusUrlAct = fileMenu->addAction(QStringLiteral("Open Location..."), this, [this]() {
        m_urlBar->setFocus();
        m_urlBar->selectAll();
    });
    focusUrlAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L));

    fileMenu->addSeparator();
    auto *prefsAct = fileMenu->addAction(QStringLiteral("Settings..."), this, &BrowserWindow::onOpenSettings);
    prefsAct->setShortcut(QKeySequence::Preferences);
    prefsAct->setMenuRole(QAction::PreferencesRole);

    auto *viewMenu = menuBar()->addMenu(QStringLiteral("&View"));
    auto *reloadAct = viewMenu->addAction(QStringLiteral("Reload Page"), this, &BrowserWindow::onReload);
    reloadAct->setShortcut(QKeySequence::Refresh);

    auto *zoomInAct = viewMenu->addAction(QStringLiteral("Zoom In"), this, [this]() {
        if (auto *p = currentPart()) p->setZoomFactor(qMin(300, p->zoomFactor() + 10));
    });
    zoomInAct->setShortcut(QKeySequence::ZoomIn);

    auto *zoomOutAct = viewMenu->addAction(QStringLiteral("Zoom Out"), this, [this]() {
        if (auto *p = currentPart()) p->setZoomFactor(qMax(50, p->zoomFactor() - 10));
    });
    zoomOutAct->setShortcut(QKeySequence::ZoomOut);

    auto *zoomResetAct = viewMenu->addAction(QStringLiteral("Actual Size"), this, [this]() {
        if (auto *p = currentPart()) p->setZoomFactor(BrowserSettings::instance().defaultZoomPercent());
    });
    zoomResetAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));

    viewMenu->addSeparator();
    auto *devToolsAct = viewMenu->addAction(QStringLiteral("Toggle DevTools Console"), this, &BrowserWindow::onToggleDevTools);
    devToolsAct->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_I));

    auto *historyMenu = menuBar()->addMenu(QStringLiteral("&History"));
    auto *backMenuAct = historyMenu->addAction(QStringLiteral("Back"), this, &BrowserWindow::onBack);
    backMenuAct->setShortcut(QKeySequence::Back);
    auto *fwdMenuAct = historyMenu->addAction(QStringLiteral("Forward"), this, &BrowserWindow::onForward);
    fwdMenuAct->setShortcut(QKeySequence::Forward);
}

void BrowserWindow::applyTheme() {
    auto mode = BrowserSettings::instance().themeMode();
    bool useDark = true;
    if (mode == BrowserSettings::ThemeMode::Light) {
        useDark = false;
    } else if (mode == BrowserSettings::ThemeMode::System) {
        useDark = (QApplication::palette().color(QPalette::Window).lightness() < 128);
    }
    setStyleSheet(buildThemeStylesheet(useDark));
}

void BrowserWindow::rebuildBookmarksBar() {
    if (!m_bookmarksBar) return;
    auto &cfg = BrowserSettings::instance();
    m_bookmarksBar->setVisible(cfg.showBookmarksBar());

    auto *lay = qobject_cast<QHBoxLayout *>(m_bookmarksBar->layout());
    if (!lay) return;
    while (QLayoutItem *item = lay->takeAt(0)) {
        if (item->widget()) {
            item->widget()->hide();
            item->widget()->deleteLater();
        }
        delete item;
    }

    for (const auto &bm : cfg.bookmarks()) {
        auto *btn = new QPushButton(bm.title, m_bookmarksBar);
        btn->setObjectName(QStringLiteral("BookmarkPill"));
        btn->setToolTip(bm.url);
        btn->setCursor(Qt::PointingHandCursor);
        const QString targetUrl = bm.url;
        connect(btn, &QPushButton::clicked, this, [this, targetUrl]() {
            navigateTo(targetUrl);
        });
        lay->addWidget(btn);
    }
    lay->addStretch();
}

void BrowserWindow::rebuildExtensionsBar() {
    if (!m_extensionsBar) return;
    auto *lay = qobject_cast<QHBoxLayout *>(m_extensionsBar->layout());
    if (!lay) return;
    while (QLayoutItem *item = lay->takeAt(0)) {
        if (item->widget()) {
            item->widget()->hide();
            item->widget()->deleteLater();
        }
        delete item;
    }

    const auto exts = Hooda::ExtensionManager::instance().extensions();
    for (const auto &ext : exts) {
        if (!ext.enabled) continue;
        auto *btn = new QPushButton(m_extensionsBar);
        btn->setObjectName(QStringLiteral("ActionBtn"));
        btn->setCursor(Qt::PointingHandCursor);
        btn->setToolTip(QStringLiteral("%1 (%2) — Click to open extension popup")
                            .arg(ext.actionTitle.isEmpty() ? ext.name : ext.actionTitle, ext.version));

        bool iconLoaded = false;
        if (!ext.actionIcon.isEmpty()) {
            const QString iconPath = QDir(ext.rootPath).filePath(ext.actionIcon);
            if (QFileInfo::exists(iconPath)) {
                QIcon ic(iconPath);
                if (!ic.isNull()) {
                    btn->setIcon(ic);
                    btn->setIconSize(QSize(16, 16));
                    iconLoaded = true;
                }
            }
        }
        if (!iconLoaded) {
            btn->setText(ext.name.left(2).toUpper());
        }
        const QString extId = ext.id;
        connect(btn, &QPushButton::clicked, this, [this, extId, btn]() {
            openExtensionPopup(extId, btn);
        });
        lay->addWidget(btn);
    }

    auto *mgrBtn = new QPushButton(QStringLiteral("🧩"), m_extensionsBar);
    mgrBtn->setObjectName(QStringLiteral("NavBtn"));
    mgrBtn->setToolTip(QStringLiteral("Manage Extensions (Chrome .crx / Firefox .xpi / Unpacked)"));
    mgrBtn->setCursor(Qt::PointingHandCursor);
    connect(mgrBtn, &QPushButton::clicked, this, [this]() {
        openSettingsTab(6); // Extensions section in about:settings
    });
    lay->addWidget(mgrBtn);
}

void BrowserWindow::openExtensionPopup(const QString &extId, QWidget *anchor) {
    const auto *ext = Hooda::ExtensionManager::instance().findById(extId);
    if (!ext) return;

    auto *dlg = new QDialog(this, Qt::Popup | Qt::FramelessWindowHint);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->resize(360, 440);

    auto *lay = new QVBoxLayout(dlg);
    lay->setContentsMargins(1, 1, 1, 1);

    auto *popupPart = new KHTMLPart(dlg, dlg);
    popupPart->setJScriptEnabled(true);
    popupPart->setAutoloadImages(true);
    lay->addWidget(popupPart->widget());

    QUrl baseUrl;
    const QString html = Hooda::ExtensionManager::instance().buildPopupDocumentHtml(extId, &baseUrl);
    popupPart->begin(baseUrl);
    popupPart->write(html);
    popupPart->end();

    if (anchor) {
        QPoint pos = anchor->mapToGlobal(QPoint(anchor->width() - dlg->width(), anchor->height() + 4));
        dlg->move(pos);
    }
    dlg->show();
}

void BrowserWindow::openSettingsTab(int sectionIndex) {
    // Reuse existing about:settings tab if already open
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].settingsPage) {
            m_tabs->setCurrentIndex(i);
            if (sectionIndex >= 0) {
                m_entries[i].settingsPage->selectSection(sectionIndex);
            }
            return;
        }
    }

    auto *page = new SettingsPage(m_tabs);
    if (sectionIndex >= 0) {
        page->selectSection(sectionIndex);
    }
    connect(page, &SettingsPage::openUrlRequested, this, [this](const QString &url) {
        createTab(BrowserSettings::instance().resolveAddressInput(url));
    });

    TabEntry entry;
    entry.settingsPage = page;
    entry.history.append(QUrl(QStringLiteral("about:settings")));
    entry.historyIndex = 0;
    m_entries.append(entry);

    int idx = m_tabs->addTab(page, QStringLiteral("⚙ Settings"));
    m_tabs->setCurrentIndex(idx);
    m_urlBar->setText(QStringLiteral("about:settings"));
    updateSecurityAndBookmarkBadges(QUrl(QStringLiteral("about:settings")));
    updateNavigationState();
}

KHTMLPart *BrowserWindow::createTab(const QUrl &url) {
    if (url.toString() == QLatin1String("about:settings")) {
        openSettingsTab();
        return nullptr;
    }

    auto &cfg = BrowserSettings::instance();

    auto *part = new KHTMLPart(this, this);
    part->setJScriptEnabled(cfg.javascriptEnabled());
    part->setJavaEnabled(false);
    part->setPluginsEnabled(false);
    part->setAutoloadImages(cfg.autoLoadImages());
    part->setZoomFactor(cfg.defaultZoomPercent());

    TabEntry entry;
    entry.part = part;
    m_entries.append(entry);

    int idx = m_tabs->addTab(part->widget(), QStringLiteral("New Tab"));
    m_tabs->setCurrentIndex(idx);

    connect(part, &KParts::Part::setWindowCaption, this, [this, part](const QString &caption) {
        int i = m_tabs->indexOf(part->widget());
        if (i >= 0) {
            m_tabs->setTabText(i, caption.isEmpty() ? QStringLiteral("Hooda") : caption.left(28));
            if (i == m_tabs->currentIndex()) {
                setWindowTitle(caption.isEmpty() ? QStringLiteral("Hooda") : caption + QStringLiteral(" — Hooda"));
            }
        }
    });

    connect(part, &KHTMLPart::onURL, this, [this](const QString &hovered) {
        statusBar()->showMessage(hovered.isEmpty() ? QStringLiteral("Ready") : hovered);
    });

    connect(part->browserExtension(), &KParts::BrowserExtension::openUrlRequest,
            this, [this, part](const QUrl &reqUrl, const KParts::OpenUrlArguments &, const KParts::BrowserArguments &bargs) {
        if (reqUrl.toString() == QLatin1String("about:settings")) {
            openSettingsTab();
            return;
        }
        if (bargs.newTab() || bargs.forcesNewWindow()) {
            createTab(reqUrl);
            return;
        }
        int i = m_tabs->indexOf(part->widget());
        if (i >= 0 && i < m_entries.size()) {
            auto &e = m_entries[i];
            while (e.history.size() > e.historyIndex + 1) e.history.removeLast();
            e.history.append(reqUrl);
            e.historyIndex = e.history.size() - 1;
        }
        part->browserExtension()->setBrowserArguments(bargs);
        loadUrlInPart(part, reqUrl);
        if (part == currentPart()) {
            m_urlBar->setText(reqUrl.toString());
            updateSecurityAndBookmarkBadges(reqUrl);
            updateNavigationState();
        }
    });

    connect(part->browserExtension(), &KParts::BrowserExtension::loadingProgress,
            this, [this](int percent) {
        m_progress->setVisible(percent > 0 && percent < 100);
        m_progress->setValue(percent);
    });

    connect(part, QOverload<>::of(&KParts::ReadOnlyPart::completed), this, [this, part]() {
        m_progress->setVisible(false);
        const QUrl actualUrl = part->url();
        if (actualUrl.isValid() && !actualUrl.isEmpty()) {
            Hooda::ExtensionManager::instance().injectIntoPart(part, actualUrl);
        }
        if (part == currentPart()) {
            if (actualUrl.isValid() && !actualUrl.isEmpty()) {
                m_urlBar->setText(actualUrl.toString() == QLatin1String("about:blank") ? QString() : actualUrl.toString());
                updateSecurityAndBookmarkBadges(actualUrl);
            }
            statusBar()->showMessage(QStringLiteral("Done"));
            updateSourceInspector();
        }
    });

    if (url.isValid() && !url.isEmpty()) {
        loadUrlInPart(part, url);
        m_urlBar->setText(url.toString() == QLatin1String("about:blank") ? QString() : url.toString());
        updateSecurityAndBookmarkBadges(url);
        int i = m_tabs->indexOf(part->widget());
        if (i >= 0 && i < m_entries.size()) {
            m_entries[i].history.append(url);
            m_entries[i].historyIndex = 0;
        }
    }
    updateNavigationState();
    return part;
}

void BrowserWindow::loadUrlInPart(KHTMLPart *part, const QUrl &url) {
    if (!part) return;
    const QString s = url.toString();
    if (s == QLatin1String("about:hooda") || s == QLatin1String("about:neonexus")) {
        part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
        loadWelcomePage(part);
    } else if (s == QLatin1String("about:blank")) {
        part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
        loadBlankPage(part);
    } else {
        part->openUrl(url);
    }
}

void BrowserWindow::loadWelcomePage(KHTMLPart *part) {
    if (!part) return;
    part->begin(QUrl(QStringLiteral("about:hooda")));
    part->write(welcomeHtml());
    part->end();
}

void BrowserWindow::loadBlankPage(KHTMLPart *part) {
    if (!part) return;
    part->begin(QUrl(QStringLiteral("about:blank")));
    part->write(QStringLiteral("<!DOCTYPE html><html><head><title>New Tab</title></head><body></body></html>"));
    part->end();
}

KHTMLPart *BrowserWindow::currentPart() const {
    int idx = m_tabs ? m_tabs->currentIndex() : -1;
    if (idx >= 0 && idx < m_entries.size()) {
        return m_entries[idx].part;
    }
    return nullptr;
}

void BrowserWindow::navigateTo(const QString &input) {
    const QUrl url = BrowserSettings::instance().resolveAddressInput(input);
    if (!url.isValid() || url.isEmpty()) return;

    if (url.toString() == QLatin1String("about:settings")) {
        openSettingsTab();
        return;
    }

    KHTMLPart *part = currentPart();
    if (!part) {
        // Active tab is about:settings; open a web tab for the navigation
        createTab(url);
        return;
    }

    part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
    loadUrlInPart(part, url);

    m_urlBar->setText(url.toString() == QLatin1String("about:blank") ? QString() : url.toString());
    updateSecurityAndBookmarkBadges(url);

    int idx = m_tabs->currentIndex();
    if (idx >= 0 && idx < m_entries.size()) {
        auto &e = m_entries[idx];
        while (e.history.size() > e.historyIndex + 1) e.history.removeLast();
        e.history.append(url);
        e.historyIndex = e.history.size() - 1;
    }
    if (part->view()) {
        part->view()->setFocus();
    }
    updateNavigationState();
}

void BrowserWindow::onAddressEntered() { navigateTo(m_urlBar->text()); }

void BrowserWindow::onTabChanged(int index) {
    if (index >= 0 && index < m_entries.size()) {
        const auto &e = m_entries[index];
        QUrl url;
        if (e.settingsPage) {
            url = QUrl(QStringLiteral("about:settings"));
            setWindowTitle(QStringLiteral("Settings — Hooda"));
        } else if (e.historyIndex >= 0 && e.historyIndex < e.history.size()) {
            url = e.history[e.historyIndex];
        } else if (e.part) {
            url = e.part->url();
        }
        const QString txt = url.toString();
        m_urlBar->setText(txt == QLatin1String("about:blank") ? QString() : txt);
        updateSecurityAndBookmarkBadges(url);
        updateSourceInspector();
    }
    updateNavigationState();
}

void BrowserWindow::onTabCloseRequested(int index) {
    if (m_entries.size() <= 1) return;
    if (index >= 0 && index < m_entries.size()) {
        auto entry = m_entries[index];
        m_tabs->removeTab(index);
        m_entries.removeAt(index);
        delete entry.part;
        delete entry.settingsPage;
    }
    updateNavigationState();
}

void BrowserWindow::onReload() {
    if (auto *p = currentPart()) {
        p->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
        loadUrlInPart(p, p->url());
    }
}

void BrowserWindow::onStop() {
    if (auto *p = currentPart()) p->closeUrl();
}

void BrowserWindow::onBack() {
    int idx = m_tabs->currentIndex();
    if (idx < 0 || idx >= m_entries.size()) return;
    auto &e = m_entries[idx];
    if (e.part && e.historyIndex > 0) {
        e.historyIndex--;
        const QUrl url = e.history[e.historyIndex];
        m_urlBar->setText(url.toString() == QLatin1String("about:blank") ? QString() : url.toString());
        updateSecurityAndBookmarkBadges(url);
        e.part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
        loadUrlInPart(e.part, url);
    }
    updateNavigationState();
}

void BrowserWindow::onForward() {
    int idx = m_tabs->currentIndex();
    if (idx < 0 || idx >= m_entries.size()) return;
    auto &e = m_entries[idx];
    if (e.part && e.historyIndex + 1 < e.history.size()) {
        e.historyIndex++;
        const QUrl url = e.history[e.historyIndex];
        m_urlBar->setText(url.toString() == QLatin1String("about:blank") ? QString() : url.toString());
        updateSecurityAndBookmarkBadges(url);
        e.part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
        loadUrlInPart(e.part, url);
    }
    updateNavigationState();
}

void BrowserWindow::onHome() {
    const QUrl home = BrowserSettings::instance().resolvedHomeUrl();
    navigateTo(home.toString());
}

void BrowserWindow::onToggleDevTools() {
    m_devToolsDock->setVisible(!m_devToolsDock->isVisible());
    if (m_devToolsDock->isVisible()) {
        updateSourceInspector();
        m_consoleInput->setFocus();
    }
}

void BrowserWindow::onOpenSettings() {
    openSettingsTab();
}

void BrowserWindow::onToggleBookmark() {
    auto *p = currentPart();
    if (!p) return;
    const QString url = p->url().toString();
    if (url.isEmpty() || url.startsWith(QLatin1String("about:"))) return;

    auto &cfg = BrowserSettings::instance();
    if (cfg.isBookmarked(url)) {
        cfg.removeBookmark(url);
    } else {
        QString title = p->htmlDocument().title().string();
        if (title.isEmpty()) title = p->url().host();
        cfg.addBookmark(title, url);
    }
    updateSecurityAndBookmarkBadges(p->url());
}

void BrowserWindow::onConsoleCommand() {
    const QString code = m_consoleInput->text().trimmed();
    if (code.isEmpty()) return;
    m_consoleInput->clear();
    appendConsoleLine(QStringLiteral("cmd"), QStringLiteral("> ") + code);

    auto *p = currentPart();
    if (!p) {
        appendConsoleLine(QStringLiteral("warn"), QStringLiteral("No active web tab."));
        return;
    }
    if (auto *proxy = KJSProxy::proxy(p)) {
        if (auto *rt = proxy->nexusRuntime()) {
            const QString res = rt->evaluateForConsole(code);
            appendConsoleLine(QStringLiteral("result"), QStringLiteral("← ") + res);
            return;
        }
    }
    appendConsoleLine(QStringLiteral("warn"), QStringLiteral("NexusJS runtime unavailable for this tab."));
}

void BrowserWindow::appendConsoleLine(const QString &level, const QString &text) {
    if (!m_consoleOutput) return;
    const QString prefix = (level == QLatin1String("cmd") || level == QLatin1String("result"))
        ? QString()
        : QStringLiteral("[%1] ").arg(level.toUpper());
    m_consoleOutput->appendPlainText(prefix + text);
}

void BrowserWindow::applySettingsToTabs() {
    auto &cfg = BrowserSettings::instance();
    applyTheme();
    updateUrlPlaceholder();
    rebuildBookmarksBar();
    for (const auto &entry : m_entries) {
        if (entry.part) {
            entry.part->setJScriptEnabled(cfg.javascriptEnabled());
            entry.part->setAutoloadImages(cfg.autoLoadImages());
            entry.part->setZoomFactor(cfg.defaultZoomPercent());
        }
    }
}

void BrowserWindow::updateUrlPlaceholder() {
    if (!m_urlBar) return;
    const QString engine = BrowserSettings::instance().activeSearchEngineName();
    m_urlBar->setPlaceholderText(QStringLiteral("Search with %1 or enter URL...").arg(engine));
}

void BrowserWindow::updateSecurityAndBookmarkBadges(const QUrl &url) {
    if (m_protoBadge) {
        const QString scheme = url.scheme().toLower();
        if (scheme == QLatin1String("https")) {
            m_protoBadge->setText(QStringLiteral("🔒"));
            m_protoBadge->setToolTip(QStringLiteral("Secure HTTPS connection"));
        } else if (scheme == QLatin1String("about")) {
            m_protoBadge->setText(QStringLiteral("⚡"));
            m_protoBadge->setToolTip(QStringLiteral("Hooda internal page"));
        } else {
            m_protoBadge->setText(QStringLiteral("🌐"));
            m_protoBadge->setToolTip(url.scheme());
        }
    }
    if (m_bookmarkBtn) {
        const bool canBookmark = !url.isEmpty() && url.scheme() != QLatin1String("about");
        m_bookmarkBtn->setEnabled(canBookmark);
        const bool marked = canBookmark && BrowserSettings::instance().isBookmarked(url.toString());
        m_bookmarkBtn->setText(marked ? QStringLiteral("★") : QStringLiteral("☆"));
        m_bookmarkBtn->setToolTip(marked ? QStringLiteral("Remove bookmark") : QStringLiteral("Bookmark this page"));
    }
}

void BrowserWindow::updateNavigationState() {
    int idx = m_tabs->currentIndex();
    bool canBack = false, canFwd = false, isWeb = false;
    if (idx >= 0 && idx < m_entries.size()) {
        const auto &e = m_entries[idx];
        isWeb = (e.part != nullptr);
        canBack = isWeb && (e.historyIndex > 0);
        canFwd = isWeb && (e.historyIndex + 1 < e.history.size());
    }
    m_backBtn->setEnabled(canBack);
    m_forwardBtn->setEnabled(canFwd);
    m_reloadBtn->setEnabled(isWeb);
}

void BrowserWindow::updateSourceInspector() {
    if (!m_devToolsDock->isVisible()) return;
    auto *p = currentPart();
    if (!p) {
        m_sourceView->setPlainText(QStringLiteral("(Settings page — no HTML DOM)"));
        return;
    }
    DOM::HTMLDocument doc = p->htmlDocument();
    if (!doc.isNull() && !doc.documentElement().isNull()) {
        m_sourceView->setPlainText(p->documentSource());
    } else {
        m_sourceView->setPlainText(QStringLiteral("(No document loaded)"));
    }
}

} // namespace NeoNexus
