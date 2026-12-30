#include "BrowserWindow.h"
#include "GpuAccel.h"
#include "HoodaIcons.h"
#include "Settings.h"
#include "SettingsPage.h"

#include <ExtensionManager.h>
#include <NexusJSRuntime.h>
#include <ecma/kjs_proxy.h>
#include <khtml_part.h>
#include <khtmlview.h>
#include <kio/jobclasses.h>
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
#include <QMessageBox>
#include <QPalette>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyleHints>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>

namespace NeoNexus {

QIcon BrowserWindow::hoodaAppIcon(bool privateMode) {
    QIcon icon;
    if (privateMode) {
        icon.addFile(QStringLiteral(":/hooda/brand/icon-private-512.png"));
        return icon;
    }
    icon.addFile(QStringLiteral(":/hooda/brand/icon-16.png"), QSize(16, 16));
    icon.addFile(QStringLiteral(":/hooda/brand/icon-24.png"), QSize(24, 24));
    icon.addFile(QStringLiteral(":/hooda/brand/icon-32.png"), QSize(32, 32));
    icon.addFile(QStringLiteral(":/hooda/brand/icon-48.png"), QSize(48, 48));
    icon.addFile(QStringLiteral(":/hooda/brand/icon-128.png"), QSize(128, 128));
    icon.addFile(QStringLiteral(":/hooda/brand/icon-256.png"), QSize(256, 256));
    return icon;
}

// New Tab Page — faithful to Hooda Brand Guidelines v2.0 (Page 14):
// Bandana teal (#12A5A1) ground, drawn hooda wordmark (white tips), white search box,
// Shannon's silhouette rising cleanly from the bottom-right edge, Mask (#1B1513) text on teal.
static QString newTabHtml() {
    auto &cfg = BrowserSettings::instance();
    const QString tpl = cfg.activeSearchTemplate();
    QString actionUrl = QStringLiteral("https://html.duckduckgo.com/html/");
    QString queryParam = QStringLiteral("q");
    if (tpl.contains(QLatin1String("wikipedia.org"))) {
        actionUrl = QStringLiteral("https://en.wikipedia.org/w/index.php");
        queryParam = QStringLiteral("search");
    } else if (tpl.contains(QLatin1String("bing.com"))) {
        actionUrl = QStringLiteral("https://www.bing.com/search");
    } else if (tpl.contains(QLatin1String("google.com"))) {
        actionUrl = QStringLiteral("https://www.google.com/search");
    } else if (tpl.contains(QLatin1String("brave.com"))) {
        actionUrl = QStringLiteral("https://search.brave.com/search");
    }

    return QStringLiteral(R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>New tab</title>
<style>
* { box-sizing: border-box; }
html, body {
    margin: 0;
    padding: 0;
    height: 100%;
    background-color: #12A5A1;
    color: #1B1513;
    font-family: 'Figtree', -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif;
    overflow: hidden;
}
.canvas {
    position: relative;
    width: 100%;
    height: 100%;
    min-height: 620px;
    background-color: #12A5A1;
}
.left-col {
    position: relative;
    z-index: 2;
    padding: 150px 0 0 76px;
    max-width: 560px;
}
.wordmark {
    display: block;
    height: 64px;
    width: auto;
    margin: 0 0 28px 0;
}
.search-box {
    display: flex;
    align-items: center;
    background-color: #FFFFFF;
    border-radius: 14px;
    padding: 6px 8px 6px 18px;
    width: 440px;
    max-width: 100%;
}
.search-box input[type="text"] {
    flex: 1;
    border: none;
    outline: none;
    background-color: #FFFFFF;
    color: #1B1513;
    font-size: 16px;
    padding: 10px 6px;
    font-family: 'Figtree', -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif;
}
.search-box button {
    border: none;
    background-color: #1B1513;
    color: #FFFFFF;
    border-radius: 10px;
    padding: 10px 18px;
    font-size: 14px;
    font-weight: 600;
    cursor: pointer;
    font-family: 'Figtree', -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif;
}
.quick-links {
    display: flex;
    flex-wrap: wrap;
    gap: 10px;
    margin-top: 22px;
}
.quick-links a {
    color: #1B1513;
    background-color: rgba(255, 255, 255, 0.28);
    text-decoration: none;
    padding: 7px 14px;
    border-radius: 10px;
    font-size: 14px;
    font-weight: 600;
}
.quick-links a:hover {
    background-color: rgba(255, 255, 255, 0.48);
}
.shannon {
    position: fixed;
    right: 36px;
    bottom: 0;
    width: 420px;
    height: 420px;
    pointer-events: none;
    z-index: 1;
}
</style>
</head>
<body>
<div class="canvas">
    <div class="left-col">
        <img class="wordmark" src="qrc:/hooda/brand/wordmark-on-colour.png" alt="hooda" />
        <form class="search-box" action="%1" method="get">
            <input type="text" name="%2" placeholder="Search the web" autocomplete="off" />
            <button type="submit">Search</button>
        </form>
        <div class="quick-links">
            <a href="https://html.duckduckgo.com/html/">DuckDuckGo</a>
            <a href="https://en.wikipedia.org">Wikipedia</a>
            <a href="https://news.ycombinator.com">Hacker News</a>
            <a href="https://github.com/ShalalaX/hooda-browser">GitHub</a>
        </div>
    </div>
    <img class="shannon" src="qrc:/hooda/brand/icon-square-512.png" alt="" />
</div>
</body>
</html>
)HTML").arg(actionUrl.toHtmlEscaped(), queryParam.toHtmlEscaped());
}

// Private Window Page — faithful to Hooda Brand Guidelines v2.0 (Page 15):
// Warm black (#1B1513) ground, fawn-coat private icon centered, plain calm copy.
static QString privateTabHtml() {
    return QStringLiteral(R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Private tab</title>
<style>
* { box-sizing: border-box; }
html, body {
    margin: 0;
    padding: 0;
    height: 100%;
    background-color: #1B1513;
    color: #FFFFFF;
    font-family: 'Figtree', -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif;
}
.wrap {
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    min-height: 540px;
    padding: 48px 24px;
    text-align: center;
}
.mark {
    width: 170px;
    height: 170px;
    margin-bottom: 24px;
}
h1 {
    margin: 0 0 12px 0;
    font-family: 'Outfit', -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif;
    font-size: 28px;
    font-weight: 600;
    color: #FFFFFF;
}
p {
    margin: 0;
    max-width: 440px;
    font-size: 16px;
    line-height: 1.55;
    color: #D6CFC9;
}
</style>
</head>
<body>
<div class="wrap">
    <img class="mark" src="qrc:/hooda/brand/icon-private-512.png" alt="Hooda private window" />
    <h1>Private window</h1>
    <p>Hooda won&#39;t save this window&#39;s history or cookies. Your network and the sites you visit can still see you.</p>
</div>
</body>
</html>
)HTML");
}

// Hooda Brand Guidelines v2.0 Theme Stylesheets:
// - Default / Hooda (Light): Bandana Teal (#12A5A1) tab strip, Blaze White (#FFFFFF) active tab & toolbar,
//   Sand (#F4EDE4) omnibox & quiet surfaces, Mask (#1B1513) text on teal/white/sand/lilac, Deep Teal (#0A6664) links.
// - Dark / Private: Mask warm black (#1B1513) chrome, warm #261F1C omnibox & cards, Blaze White (#FFFFFF) text,
//   Coat (#D6A469) warm accents (WCAG 8.0:1 on Mask).
static QString buildThemeStylesheet(bool dark, bool privateMode) {
    if (dark || privateMode) {
        return QStringLiteral(R"QSS(
QMainWindow, QWidget#ChromeRoot {
    background-color: #1B1513;
    color: #FFFFFF;
}
QMenuBar {
    background-color: #1B1513;
    color: #E7E0DA;
    border-bottom: 1px solid #2B221F;
}
QMenuBar::item:selected {
    background-color: #2E2521;
    color: #FFFFFF;
}
QMenu {
    background-color: #241D1A;
    color: #FFFFFF;
    border: 1px solid #3A302B;
}
QMenu::item:selected {
    background-color: #D6A469;
    color: #1B1513;
}
QWidget#TabStrip {
    background-color: #1B1513;
}
QTabBar#BrowserTabBar {
    background-color: #1B1513;
    qproperty-drawBase: 0;
}
QTabBar#BrowserTabBar::tab {
    background-color: #1B1513;
    color: #B5ACA6;
    border: none;
    border-top-left-radius: 10px;
    border-top-right-radius: 10px;
    padding: 8px 14px;
    margin-top: 6px;
    margin-left: 4px;
    min-width: 120px;
    max-width: 220px;
}
QTabBar#BrowserTabBar::tab:selected {
    background-color: #29211E;
    color: #FFFFFF;
    font-weight: 600;
}
QTabBar#BrowserTabBar::tab:hover:!selected {
    background-color: #241D1A;
    color: #FFFFFF;
}
QPushButton#NewTabBtn {
    background-color: transparent;
    color: #D6CFC9;
    border: none;
    border-radius: 13px;
    min-width: 26px;
    min-height: 26px;
    margin: 6px 6px 2px 4px;
    font-size: 16px;
    font-weight: 600;
}
QPushButton#NewTabBtn:hover {
    background-color: #2E2521;
    color: #FFFFFF;
}
QWidget#NavBar {
    background-color: #29211E;
    border-bottom: 1px solid #3A302B;
}
QWidget#BookmarksBar {
    background-color: #211A17;
    border-bottom: 1px solid #332925;
}
QPushButton#NavBtn {
    background-color: transparent;
    color: #E7E0DA;
    border: none;
    border-radius: 14px;
    font-size: 15px;
    min-width: 28px;
    min-height: 28px;
    padding: 0 6px;
}
QPushButton#NavBtn:hover {
    background-color: #3A302B;
    color: #FFFFFF;
}
QPushButton#NavBtn:disabled {
    color: #5C504A;
}
QPushButton#ActionBtn {
    background-color: #332925;
    color: #FFFFFF;
    border: 1px solid #473A34;
    border-radius: 10px;
    font-size: 12px;
    font-weight: 600;
    padding: 5px 12px;
}
QPushButton#ActionBtn:hover {
    background-color: #423630;
}
QFrame#Omnibox {
    background-color: #1B1513;
    border: 1px solid #3D322D;
    border-radius: 10px;
}
QFrame#Omnibox:focus-within {
    border: 1px solid #D6A469;
}
QLineEdit#UrlInput {
    background-color: transparent;
    color: #FFFFFF;
    border: none;
    font-size: 13px;
    padding: 5px 4px;
    selection-background-color: #D6A469;
    selection-color: #1B1513;
}
QPushButton#SecurityBtn {
    background-color: transparent;
    color: #A89F9A;
    border: none;
    border-radius: 8px;
    padding: 2px 6px;
    min-width: 24px;
    min-height: 24px;
    font-size: 12px;
}
QPushButton#SecurityBtn:hover {
    background-color: #2E2521;
}
QPushButton#TabCloseBtn {
    background-color: transparent;
    border: none;
    border-radius: 8px;
    min-width: 18px;
    min-height: 18px;
    max-width: 18px;
    max-height: 18px;
    padding: 0;
}
QPushButton#TabCloseBtn:hover {
    background-color: rgba(255, 255, 255, 0.16);
}
QPushButton#BookmarkStar {
    background-color: transparent;
    color: #A89F9A;
    border: none;
    font-size: 15px;
    padding: 0 8px 0 4px;
}
QPushButton#BookmarkStar:hover {
    color: #D6A469;
}
QPushButton#BookmarkPill {
    background-color: transparent;
    color: #D6CFC9;
    border: none;
    border-radius: 8px;
    padding: 3px 10px;
    font-size: 12px;
}
QPushButton#BookmarkPill:hover {
    background-color: #332925;
    color: #FFFFFF;
}
QStatusBar {
    background-color: #1B1513;
    color: #A89F9A;
    border-top: 1px solid #2E2521;
    font-size: 11px;
}
QDockWidget {
    color: #FFFFFF;
}
QDockWidget::title {
    background-color: #241D1A;
    padding: 6px 10px;
    border-top: 1px solid #3A302B;
    font-weight: 600;
}
QPlainTextEdit#ConsoleOutput, QPlainTextEdit#SourceView {
    background-color: #1B1513;
    color: #F4EDE4;
    border: none;
    font-family: Consolas, Menlo, Monaco, monospace;
    font-size: 12px;
}
QLineEdit#ConsoleInput {
    background-color: #241D1A;
    color: #D6A469;
    border: none;
    border-top: 1px solid #3A302B;
    padding: 7px 10px;
    font-family: Consolas, Menlo, Monaco, monospace;
    font-size: 12px;
}
KHTMLView {
    background-color: #FFFFFF;
}
/* Hooda Dark Settings Page (Mask #1B1513 + Coat #D6A469) */
QWidget#SettingsPageRoot, QStackedWidget#SettingsContent, QWidget#SettingsSectionBody,
QWidget#SettingsPageRoot QScrollArea, QWidget#SettingsPageRoot QScrollArea > QWidget > QWidget {
    background-color: #1B1513;
    color: #FFFFFF;
}
QWidget#SettingsPageRoot QLabel, QWidget#SettingsPageRoot QCheckBox {
    color: #FFFFFF;
    background-color: transparent;
}
QFrame#SettingsSidebar {
    background-color: #231C19;
    border-right: 1px solid #362C28;
}
QLabel#SettingsBrandSub {
    font-size: 12px;
    color: #B5ACA6;
}
QListWidget#SettingsNavList {
    background-color: transparent;
    color: #D6CFC9;
    outline: none;
    font-size: 13px;
}
QListWidget#SettingsNavList::item {
    padding: 9px 12px;
    border-radius: 8px;
    margin: 2px 0;
}
QListWidget#SettingsNavList::item:selected {
    background-color: #D6A469;
    color: #1B1513;
    font-weight: 600;
}
QListWidget#SettingsNavList::item:hover:!selected {
    background-color: #302622;
    color: #FFFFFF;
}
QLabel#SavedToast {
    background-color: #D6A469;
    color: #1B1513;
    border-radius: 8px;
    padding: 6px 10px;
    font-size: 12px;
    font-weight: 600;
}
QLabel#SectionHeading {
    font-size: 26px;
    font-weight: 600;
    color: #FFFFFF;
}
QFrame#SettingsCard {
    background-color: #241D1A;
    border: 1px solid #382E29;
    border-radius: 12px;
}
QFrame#AboutHeroCard {
    background-color: #B9A7E8;
    border: none;
    border-radius: 14px;
}
QFrame#AboutHeroCard QLabel {
    color: #1B1513;
}
QLabel#CardTitle {
    font-size: 15px;
    font-weight: 600;
    color: #FFFFFF;
}
QLabel#CardSubtitle {
    font-size: 13px;
    color: #C2B8B2;
}
QWidget#SettingsPageRoot QComboBox, QWidget#SettingsPageRoot QLineEdit {
    background-color: #1B1513;
    color: #FFFFFF;
    border: 1px solid #473B35;
    border-radius: 8px;
    padding: 7px 10px;
}
QWidget#SettingsPageRoot QPushButton {
    background-color: #D6A469;
    color: #1B1513;
    border: none;
    border-radius: 8px;
    padding: 8px 16px;
    font-weight: 600;
}
QWidget#SettingsPageRoot QPushButton:hover {
    background-color: #E0B580;
}
QWidget#SettingsPageRoot QPushButton#DangerButton {
    background-color: #DC2626;
    color: #FFFFFF;
}
QWidget#SettingsPageRoot QPushButton#DangerButton:hover {
    background-color: #B91C1C;
}
QWidget#SettingsPageRoot QPushButton#SecondaryButton {
    background-color: #382E29;
    color: #FFFFFF;
}
QWidget#SettingsPageRoot QPushButton#SecondaryButton:hover {
    background-color: #4A3D37;
}
QWidget#SettingsPageRoot QListWidget {
    background-color: #1B1513;
    color: #FFFFFF;
    border: 1px solid #382E29;
    border-radius: 8px;
}
QWidget#SettingsPageRoot QListWidget#SettingsNavList {
    background-color: transparent;
    border: none;
}
)QSS");
    }

    // Hooda Signature Theme (Brand Guidelines v2.0, Pages 11-14):
    // Bandana Teal (#12A5A1) tab strip, Blaze White (#FFFFFF) active tab & toolbar,
    // Sand (#F4EDE4) omnibox & quiet surfaces, Mask (#1B1513) text on teal/white/sand/lilac.
    return QStringLiteral(R"QSS(
QMainWindow, QWidget#ChromeRoot {
    background-color: #FFFFFF;
    color: #1B1513;
}
QMenuBar {
    background-color: #12A5A1;
    color: #1B1513;
    border: none;
}
QMenuBar::item {
    background-color: transparent;
    color: #1B1513;
    padding: 4px 10px;
}
QMenuBar::item:selected {
    background-color: rgba(255, 255, 255, 0.25);
    color: #1B1513;
}
QMenu {
    background-color: #FFFFFF;
    color: #1B1513;
    border: 1px solid #E4DBD0;
}
QMenu::item:selected {
    background-color: #F4EDE4;
    color: #1B1513;
}
QWidget#TabStrip {
    background-color: #12A5A1;
}
QTabBar#BrowserTabBar {
    background-color: #12A5A1;
    qproperty-drawBase: 0;
}
QTabBar#BrowserTabBar::tab {
    background-color: transparent;
    color: #1B1513;
    border: none;
    border-top-left-radius: 10px;
    border-top-right-radius: 10px;
    padding: 8px 14px;
    margin-top: 6px;
    margin-left: 4px;
    min-width: 120px;
    max-width: 220px;
}
QTabBar#BrowserTabBar::tab:selected {
    background-color: #FFFFFF;
    color: #1B1513;
    font-weight: 600;
}
QTabBar#BrowserTabBar::tab:hover:!selected {
    background-color: rgba(255, 255, 255, 0.22);
    color: #1B1513;
}
QPushButton#NewTabBtn {
    background-color: transparent;
    color: #1B1513;
    border: none;
    border-radius: 13px;
    min-width: 26px;
    min-height: 26px;
    margin: 6px 6px 2px 4px;
    font-size: 16px;
    font-weight: 600;
}
QPushButton#NewTabBtn:hover {
    background-color: rgba(255, 255, 255, 0.28);
    color: #1B1513;
}
QWidget#NavBar {
    background-color: #FFFFFF;
    border-bottom: 1px solid #E8E0D6;
}
QWidget#BookmarksBar {
    background-color: #F4EDE4;
    border-bottom: 1px solid #E5DCD0;
}
QPushButton#NavBtn {
    background-color: transparent;
    color: #1B1513;
    border: none;
    border-radius: 14px;
    font-size: 15px;
    min-width: 28px;
    min-height: 28px;
    padding: 0 6px;
}
QPushButton#NavBtn:hover {
    background-color: #F4EDE4;
    color: #1B1513;
}
QPushButton#NavBtn:disabled {
    color: #B9B0A7;
}
QPushButton#ActionBtn {
    background-color: #F4EDE4;
    color: #1B1513;
    border: 1px solid #E4DBD0;
    border-radius: 10px;
    font-size: 12px;
    font-weight: 600;
    padding: 5px 12px;
}
QPushButton#ActionBtn:hover {
    background-color: #EAE0D3;
}
QFrame#Omnibox {
    background-color: #F4EDE4;
    border: 1px solid #E8E0D6;
    border-radius: 10px;
}
QFrame#Omnibox:focus-within {
    border: 1px solid #1B1513;
    background-color: #FFFFFF;
}
QLineEdit#UrlInput {
    background-color: transparent;
    color: #1B1513;
    border: none;
    font-size: 13px;
    padding: 5px 4px;
    selection-background-color: #12A5A1;
    selection-color: #1B1513;
}
QPushButton#SecurityBtn {
    background-color: transparent;
    color: #57534E;
    border: none;
    border-radius: 8px;
    padding: 2px 6px;
    min-width: 24px;
    min-height: 24px;
    font-size: 12px;
}
QPushButton#SecurityBtn:hover {
    background-color: #E5DCD0;
}
QPushButton#TabCloseBtn {
    background-color: transparent;
    border: none;
    border-radius: 8px;
    min-width: 18px;
    min-height: 18px;
    max-width: 18px;
    max-height: 18px;
    padding: 0;
}
QPushButton#TabCloseBtn:hover {
    background-color: rgba(27, 21, 19, 0.14);
}
QPushButton#BookmarkStar {
    background-color: transparent;
    color: #57534E;
    border: none;
    font-size: 15px;
    padding: 0 8px 0 4px;
}
QPushButton#BookmarkStar:hover {
    color: #1B1513;
}
QPushButton#BookmarkPill {
    background-color: transparent;
    color: #1B1513;
    border: none;
    border-radius: 8px;
    padding: 3px 10px;
    font-size: 12px;
}
QPushButton#BookmarkPill:hover {
    background-color: #E7DDD0;
}
QStatusBar {
    background-color: #F4EDE4;
    color: #57534E;
    border-top: 1px solid #E5DCD0;
    font-size: 11px;
}
QDockWidget {
    color: #1B1513;
}
QDockWidget::title {
    background-color: #F4EDE4;
    padding: 6px 10px;
    border-top: 1px solid #E5DCD0;
    font-weight: 600;
}
QPlainTextEdit#ConsoleOutput, QPlainTextEdit#SourceView {
    background-color: #FFFFFF;
    color: #1B1513;
    border: none;
    font-family: Consolas, Menlo, Monaco, monospace;
    font-size: 12px;
}
QLineEdit#ConsoleInput {
    background-color: #F4EDE4;
    color: #0A6664;
    border: none;
    border-top: 1px solid #E5DCD0;
    padding: 7px 10px;
    font-family: Consolas, Menlo, Monaco, monospace;
    font-size: 12px;
}
KHTMLView {
    background-color: #FFFFFF;
}
/* Hooda Settings Page (Sand #F4EDE4 quiet ground, White #FFFFFF cards, Mask #1B1513 text, Teal #12A5A1 active nav) */
QWidget#SettingsPageRoot, QStackedWidget#SettingsContent, QWidget#SettingsSectionBody,
QWidget#SettingsPageRoot QScrollArea, QWidget#SettingsPageRoot QScrollArea > QWidget > QWidget {
    background-color: #F4EDE4;
    color: #1B1513;
}
QWidget#SettingsPageRoot QLabel, QWidget#SettingsPageRoot QCheckBox {
    color: #1B1513;
    background-color: transparent;
}
QFrame#SettingsSidebar {
    background-color: #FFFFFF;
    border-right: 1px solid #E5DCD0;
}
QLabel#SettingsBrandSub {
    font-size: 12px;
    color: #57534E;
}
QListWidget#SettingsNavList {
    background-color: transparent;
    color: #1B1513;
    outline: none;
    font-size: 13px;
}
QListWidget#SettingsNavList::item {
    padding: 9px 12px;
    border-radius: 8px;
    margin: 2px 0;
}
QListWidget#SettingsNavList::item:selected {
    background-color: #12A5A1;
    color: #1B1513;
    font-weight: 600;
}
QListWidget#SettingsNavList::item:hover:!selected {
    background-color: #F4EDE4;
}
QLabel#SavedToast {
    background-color: #12A5A1;
    color: #1B1513;
    border-radius: 8px;
    padding: 6px 10px;
    font-size: 12px;
    font-weight: 600;
}
QLabel#SectionHeading {
    font-size: 26px;
    font-weight: 600;
    color: #1B1513;
}
QFrame#SettingsCard {
    background-color: #FFFFFF;
    border: 1px solid #E5DCD0;
    border-radius: 12px;
}
QFrame#AboutHeroCard {
    background-color: #B9A7E8;
    border: none;
    border-radius: 14px;
}
QFrame#AboutHeroCard QLabel {
    color: #1B1513;
}
QLabel#CardTitle {
    font-size: 15px;
    font-weight: 600;
    color: #1B1513;
}
QLabel#CardSubtitle {
    font-size: 13px;
    color: #57534E;
}
QWidget#SettingsPageRoot QComboBox, QWidget#SettingsPageRoot QLineEdit {
    background-color: #FFFFFF;
    color: #1B1513;
    border: 1px solid #D6CCC0;
    border-radius: 8px;
    padding: 7px 10px;
}
QWidget#SettingsPageRoot QPushButton {
    background-color: #1B1513;
    color: #FFFFFF;
    border: none;
    border-radius: 8px;
    padding: 8px 16px;
    font-weight: 600;
}
QWidget#SettingsPageRoot QPushButton:hover {
    background-color: #342A26;
}
QWidget#SettingsPageRoot QPushButton#DangerButton {
    background-color: #DC2626;
    color: #FFFFFF;
}
QWidget#SettingsPageRoot QPushButton#DangerButton:hover {
    background-color: #B91C1C;
}
QWidget#SettingsPageRoot QPushButton#SecondaryButton {
    background-color: #F4EDE4;
    color: #1B1513;
    border: 1px solid #D6CCC0;
}
QWidget#SettingsPageRoot QPushButton#SecondaryButton:hover {
    background-color: #E7DDD0;
}
QWidget#SettingsPageRoot QListWidget {
    background-color: #FFFFFF;
    color: #1B1513;
    border: 1px solid #E5DCD0;
    border-radius: 8px;
}
QWidget#SettingsPageRoot QListWidget#SettingsNavList {
    background-color: transparent;
    border: none;
}
)QSS");
}

namespace {
QList<BrowserWindow *> &normalBrowserWindows() {
    static QList<BrowserWindow *> s_windows;
    return s_windows;
}

void installSafeExtensionTabCallbacks() {
    Hooda::ExtensionManager::instance().setTabCallbacks(
        []() -> QJsonArray {
            QJsonArray arr;
            int idCounter = 1;
            // ONLY expose non-private windows so private tabs can NEVER leak to extensions
            for (BrowserWindow *win : normalBrowserWindows()) {
                if (!win || win->isPrivateMode()) continue;
                auto *tb = win->findChild<QTabBar *>(QStringLiteral("BrowserTabBar"));
                auto *stack = win->findChild<QStackedWidget *>();
                const int cur = tb ? tb->currentIndex() : -1;
                const int count = tb ? tb->count() : 0;
                for (int i = 0; i < count; ++i) {
                    QJsonObject t;
                    t.insert(QStringLiteral("id"), idCounter++);
                    t.insert(QStringLiteral("index"), i);
                    t.insert(QStringLiteral("active"), win->isActiveWindow() && i == cur);
                    t.insert(QStringLiteral("title"), tb->tabText(i));
                    QString urlStr;
                    if (stack && i < stack->count()) {
                        if (auto *kv = qobject_cast<KHTMLView *>(stack->widget(i))) {
                            if (kv->part()) urlStr = kv->part()->url().toString();
                        } else if (qobject_cast<SettingsPage *>(stack->widget(i))) {
                            urlStr = QStringLiteral("about:settings");
                        }
                    }
                    t.insert(QStringLiteral("url"), urlStr);
                    arr.append(t);
                }
            }
            return arr;
        },
        [](const QString &urlStr) {
            BrowserWindow *target = nullptr;
            for (BrowserWindow *win : normalBrowserWindows()) {
                if (win && !win->isPrivateMode()) {
                    if (win->isActiveWindow()) { target = win; break; }
                    if (!target) target = win;
                }
            }
            if (target) {
                target->createTab(BrowserSettings::instance().resolveAddressInput(urlStr));
            }
        }
    );
}
} // namespace

BrowserWindow::BrowserWindow(const QUrl &initialUrl, bool privateMode, QWidget *parent)
    : QMainWindow(parent), m_privateMode(privateMode) {
    if (m_privateMode) {
        m_privateNam = KIO::TransferJob::createPrivateNetworkManager(this);
        m_registeredPrivateWinId = static_cast<quintptr>(winId());
        KIO::TransferJob::registerPrivateWindow(m_registeredPrivateWinId, m_privateNam);
    } else {
        normalBrowserWindows().append(this);
        installSafeExtensionTabCallbacks();
    }

    setWindowIcon(hoodaAppIcon(m_privateMode));
    setupUi();
    setupMenus();
    applyTheme();

    connect(&BrowserSettings::instance(), &BrowserSettings::settingsChanged,
            this, &BrowserWindow::applySettingsToTabs);
    connect(&BrowserSettings::instance(), &BrowserSettings::bookmarksChanged,
            this, &BrowserWindow::rebuildBookmarksBar);
    connect(&Hooda::ExtensionManager::instance(), &Hooda::ExtensionManager::extensionsChanged,
            this, &BrowserWindow::rebuildExtensionsBar);
    connect(&Hooda::ExtensionManager::instance(), &Hooda::ExtensionManager::installFromUrlFinished,
            this, [this](bool ok, const QString &, const QString &msg) {
        statusBar()->showMessage(msg, 6000);
        if (!ok && (isActiveWindow() || QApplication::activeWindow() == this)) {
            QMessageBox::warning(this, QStringLiteral("Extension install"), msg);
        }
    });
    connect(&Hooda::ExtensionManager::instance(), &Hooda::ExtensionManager::packageReadyForConfirmation,
            this, [this](const QString &tempPath, const Hooda::ExtensionInfo &info, const QString &sourceHost) {
        QWidget *activeWin = QApplication::activeWindow();
        const bool isResponsible = (activeWin == this) ||
                                   (!activeWin && !normalBrowserWindows().isEmpty() && normalBrowserWindows().first() == this);
        if (!isResponsible) return;

        const QString summary = Hooda::ExtensionManager::formatPermissionSummary(info, sourceHost);
        const auto ans = QMessageBox::question(
            this, QStringLiteral("Install extension"),
            summary + QStringLiteral("\n\nInstall this extension in Hooda?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ans == QMessageBox::Yes) {
            Hooda::ExtensionManager::instance().commitPendingPackage(tempPath);
        } else {
            Hooda::ExtensionManager::instance().discardPendingPackage(tempPath);
        }
    });
    rebuildExtensionsBar();

    connect(&NeoNexus::JS::ConsoleHub::instance(), &NeoNexus::JS::ConsoleHub::messageLogged,
            this, [this](KHTMLPart *senderPart, const QString &level, const QString &msg) {
        if (!senderPart || senderPart == currentPart()) {
            appendConsoleLine(level, msg);
        }
    });

    QUrl startUrl = initialUrl;
    if (!startUrl.isValid() || startUrl.isEmpty()) {
        startUrl = m_privateMode
            ? QUrl(QStringLiteral("about:private"))
            : BrowserSettings::instance().resolvedHomeUrl();
    }

    if (startUrl.toString() == QLatin1String("about:settings")) {
        openSettingsTab();
    } else {
        createTab(startUrl);
    }
}

BrowserWindow::~BrowserWindow() {
    if (m_privateMode && m_registeredPrivateWinId != 0) {
        KIO::TransferJob::unregisterPrivateWindow(m_registeredPrivateWinId);
    }
    normalBrowserWindows().removeAll(this);
}

bool BrowserWindow::isDarkUiActive() const {
    if (m_privateMode) return true;
    auto mode = BrowserSettings::instance().themeMode();
    if (mode == BrowserSettings::ThemeMode::Dark) return true;
    if (mode == BrowserSettings::ThemeMode::Light) return false;
    return QApplication::palette().color(QPalette::Window).lightness() < 128;
}

void BrowserWindow::setupUi() {
    setWindowTitle(m_privateMode ? QStringLiteral("Private window — Hooda") : QStringLiteral("Hooda"));
    resize(1240, 840);

    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("ChromeRoot"));
    auto *rootLay = new QVBoxLayout(central);
    rootLay->setContentsMargins(0, 0, 0, 0);
    rootLay->setSpacing(0);

    // 1. Top Tab Strip (Bandana Teal #12A5A1 in default mode, Mask #1B1513 in dark/private)
    m_tabStrip = new QWidget(central);
    m_tabStrip->setObjectName(QStringLiteral("TabStrip"));
    auto *tabLay = new QHBoxLayout(m_tabStrip);
    tabLay->setContentsMargins(8, 0, 8, 0);
    tabLay->setSpacing(2);

    m_tabBar = new QTabBar(m_tabStrip);
    m_tabBar->setObjectName(QStringLiteral("BrowserTabBar"));
    m_tabBar->setTabsClosable(false); // Custom crisp HiDPI X close button attached per tab
    m_tabBar->setExpanding(false);
    m_tabBar->setElideMode(Qt::ElideRight);
    m_tabBar->setIconSize(QSize(16, 16));
    connect(m_tabBar, &QTabBar::currentChanged, this, &BrowserWindow::onTabChanged);
    tabLay->addWidget(m_tabBar);

    m_newTabBtn = new QPushButton(m_tabStrip);
    m_newTabBtn->setObjectName(QStringLiteral("NewTabBtn"));
    m_newTabBtn->setIconSize(QSize(16, 16));
    m_newTabBtn->setToolTip(QStringLiteral("New tab"));
    m_newTabBtn->setCursor(Qt::PointingHandCursor);
    connect(m_newTabBtn, &QPushButton::clicked, this, [this]() {
        createTab(m_privateMode
                      ? QUrl(QStringLiteral("about:private"))
                      : BrowserSettings::instance().resolvedNewTabUrl());
    });
    tabLay->addWidget(m_newTabBtn);
    tabLay->addStretch();

    // 2. Navigation Bar — modern Chrome/Firefox button layout with crisp HiDPI vector icons
    m_navBar = new QWidget(central);
    m_navBar->setObjectName(QStringLiteral("NavBar"));
    auto *navLay = new QHBoxLayout(m_navBar);
    navLay->setContentsMargins(10, 7, 10, 7);
    navLay->setSpacing(4);

    m_backBtn = new QPushButton(m_navBar);
    m_forwardBtn = new QPushButton(m_navBar);
    m_reloadBtn = new QPushButton(m_navBar);
    m_homeBtn = new QPushButton(m_navBar);
    for (auto *b : { m_backBtn, m_forwardBtn, m_reloadBtn, m_homeBtn }) {
        b->setObjectName(QStringLiteral("NavBtn"));
        b->setIconSize(QSize(18, 18));
        b->setFixedSize(32, 30);
        b->setCursor(Qt::PointingHandCursor);
        navLay->addWidget(b);
    }
    m_backBtn->setToolTip(QStringLiteral("Back"));
    m_forwardBtn->setToolTip(QStringLiteral("Forward"));
    m_reloadBtn->setToolTip(QStringLiteral("Reload page"));
    m_homeBtn->setToolTip(QStringLiteral("Home"));

    connect(m_backBtn, &QPushButton::clicked, this, &BrowserWindow::onBack);
    connect(m_forwardBtn, &QPushButton::clicked, this, &BrowserWindow::onForward);
    connect(m_reloadBtn, &QPushButton::clicked, this, &BrowserWindow::onReload);
    connect(m_homeBtn, &QPushButton::clicked, this, &BrowserWindow::onHome);

    // Sand rounded omnibox with clickable SSL certificate lock button + crisp bookmark star
    auto *omnibox = new QFrame(m_navBar);
    omnibox->setObjectName(QStringLiteral("Omnibox"));
    auto *omniLay = new QHBoxLayout(omnibox);
    omniLay->setContentsMargins(4, 2, 4, 2);
    omniLay->setSpacing(2);

    m_securityBtn = new QPushButton(omnibox);
    m_securityBtn->setObjectName(QStringLiteral("SecurityBtn"));
    m_securityBtn->setIconSize(QSize(15, 15));
    m_securityBtn->setCursor(Qt::PointingHandCursor);
    m_securityBtn->setToolTip(QStringLiteral("View connection and certificate information"));
    connect(m_securityBtn, &QPushButton::clicked, this, &BrowserWindow::onShowSslInfo);
    omniLay->addWidget(m_securityBtn);

    m_urlBar = new QLineEdit(omnibox);
    m_urlBar->setObjectName(QStringLiteral("UrlInput"));
    m_urlBar->setMinimumWidth(120);
    m_urlBar->setClearButtonEnabled(true);
    updateUrlPlaceholder();
    connect(m_urlBar, &QLineEdit::returnPressed, this, &BrowserWindow::onAddressEntered);
    omniLay->addWidget(m_urlBar, 1);

    m_bookmarkBtn = new QPushButton(omnibox);
    m_bookmarkBtn->setObjectName(QStringLiteral("BookmarkStar"));
    m_bookmarkBtn->setIconSize(QSize(16, 16));
    m_bookmarkBtn->setFixedSize(28, 24);
    m_bookmarkBtn->setToolTip(QStringLiteral("Bookmark this page"));
    m_bookmarkBtn->setCursor(Qt::PointingHandCursor);
    connect(m_bookmarkBtn, &QPushButton::clicked, this, &BrowserWindow::onToggleBookmark);
    omniLay->addWidget(m_bookmarkBtn);

    navLay->addWidget(omnibox, 1);

    // Right-side compact icon cluster (Extensions + Browser menu, Chrome/Firefox layout)
    m_extensionsBar = new QWidget(m_navBar);
    auto *extLay = new QHBoxLayout(m_extensionsBar);
    extLay->setContentsMargins(2, 0, 0, 0);
    extLay->setSpacing(2);
    navLay->addWidget(m_extensionsBar);

    m_menuBtn = new QPushButton(m_navBar);
    m_menuBtn->setObjectName(QStringLiteral("NavBtn"));
    m_menuBtn->setIconSize(QSize(18, 18));
    m_menuBtn->setFixedSize(32, 30);
    m_menuBtn->setToolTip(QStringLiteral("Menu (Settings, Extensions, Developer tools)"));
    m_menuBtn->setCursor(Qt::PointingHandCursor);
    connect(m_menuBtn, &QPushButton::clicked, this, &BrowserWindow::onShowBrowserMenu);
    navLay->addWidget(m_menuBtn);

    // 3. Bookmarks Bar (hidden in private windows by default)
    m_bookmarksBar = new QWidget(central);
    m_bookmarksBar->setObjectName(QStringLiteral("BookmarksBar"));
    auto *bmLay = new QHBoxLayout(m_bookmarksBar);
    bmLay->setContentsMargins(12, 4, 12, 4);
    bmLay->setSpacing(4);
    rebuildBookmarksBar();

    // 4. Tab Content Stack
    m_tabStack = new QStackedWidget(central);

    rootLay->addWidget(m_tabStrip);
    rootLay->addWidget(m_navBar);
    rootLay->addWidget(m_bookmarksBar);
    rootLay->addWidget(m_tabStack, 1);
    setCentralWidget(central);

    // Status bar & Progress
    m_progress = new QProgressBar(this);
    m_progress->setMaximumWidth(140);
    m_progress->setMaximumHeight(12);
    m_progress->setTextVisible(false);
    m_progress->setRange(0, 100);
    m_progress->setVisible(false);
    statusBar()->addPermanentWidget(m_progress);
    statusBar()->showMessage(QStringLiteral("Ready"));

    // Developer Tools Drawer (Console REPL + DOM / Source)
    m_devToolsDock = new QDockWidget(QStringLiteral("Developer tools"), this);
    m_devToolsTabs = new QTabWidget(m_devToolsDock);

    auto *consoleTab = new QWidget(m_devToolsTabs);
    auto *conLay = new QVBoxLayout(consoleTab);
    conLay->setContentsMargins(0, 0, 0, 0);
    conLay->setSpacing(0);
    m_consoleOutput = new QPlainTextEdit(consoleTab);
    m_consoleOutput->setObjectName(QStringLiteral("ConsoleOutput"));
    m_consoleOutput->setReadOnly(true);
    m_consoleOutput->setPlaceholderText(QStringLiteral("Console output appears here."));
    m_consoleInput = new QLineEdit(consoleTab);
    m_consoleInput->setObjectName(QStringLiteral("ConsoleInput"));
    m_consoleInput->setPlaceholderText(QStringLiteral("> Evaluate JavaScript in the active tab"));
    connect(m_consoleInput, &QLineEdit::returnPressed, this, &BrowserWindow::onConsoleCommand);
    conLay->addWidget(m_consoleOutput, 1);
    conLay->addWidget(m_consoleInput);
    m_devToolsTabs->addTab(consoleTab, QStringLiteral("Console"));

    m_sourceView = new QPlainTextEdit(m_devToolsTabs);
    m_sourceView->setObjectName(QStringLiteral("SourceView"));
    m_sourceView->setReadOnly(true);
    m_devToolsTabs->addTab(m_sourceView, QStringLiteral("Page source"));

    m_devToolsDock->setWidget(m_devToolsTabs);
    addDockWidget(Qt::BottomDockWidgetArea, m_devToolsDock);
    m_devToolsDock->hide();
}

void BrowserWindow::setupMenus() {
    auto *fileMenu = menuBar()->addMenu(QStringLiteral("&File"));
    auto *newTabAct = fileMenu->addAction(QStringLiteral("New tab"), this, [this]() {
        createTab(m_privateMode
                      ? QUrl(QStringLiteral("about:private"))
                      : BrowserSettings::instance().resolvedNewTabUrl());
    });
    newTabAct->setShortcut(QKeySequence::AddTab);

    auto *newPrivAct = fileMenu->addAction(QStringLiteral("New private window"), this, []() {
        auto *pw = new BrowserWindow(QUrl(QStringLiteral("about:private")), true);
        pw->setAttribute(Qt::WA_DeleteOnClose);
        pw->show();
    });
    newPrivAct->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));

    auto *closeTabAct = fileMenu->addAction(QStringLiteral("Close tab"), this, [this]() {
        onTabCloseRequested(m_tabBar->currentIndex());
    });
    closeTabAct->setShortcut(QKeySequence::Close);

    auto *focusUrlAct = fileMenu->addAction(QStringLiteral("Open location..."), this, [this]() {
        m_urlBar->setFocus();
        m_urlBar->selectAll();
    });
    focusUrlAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L));

    fileMenu->addSeparator();
    auto *prefsAct = fileMenu->addAction(QStringLiteral("Settings..."), this, &BrowserWindow::onOpenSettings);
    prefsAct->setShortcut(QKeySequence::Preferences);
    prefsAct->setMenuRole(QAction::PreferencesRole);

    auto *viewMenu = menuBar()->addMenu(QStringLiteral("&View"));
    auto *reloadAct = viewMenu->addAction(QStringLiteral("Reload page"), this, &BrowserWindow::onReload);
    reloadAct->setShortcut(QKeySequence::Refresh);

    auto *zoomInAct = viewMenu->addAction(QStringLiteral("Zoom in"), this, [this]() {
        if (auto *p = currentPart()) p->setZoomFactor(qMin(300, p->zoomFactor() + 10));
    });
    zoomInAct->setShortcut(QKeySequence::ZoomIn);

    auto *zoomOutAct = viewMenu->addAction(QStringLiteral("Zoom out"), this, [this]() {
        if (auto *p = currentPart()) p->setZoomFactor(qMax(50, p->zoomFactor() - 10));
    });
    zoomOutAct->setShortcut(QKeySequence::ZoomOut);

    auto *zoomResetAct = viewMenu->addAction(QStringLiteral("Actual size"), this, [this]() {
        if (auto *p = currentPart()) p->setZoomFactor(BrowserSettings::instance().defaultZoomPercent());
    });
    zoomResetAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_0));

    viewMenu->addSeparator();
    auto *devToolsAct = viewMenu->addAction(QStringLiteral("Developer tools"), this, &BrowserWindow::onToggleDevTools);
    devToolsAct->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_I));

    auto *historyMenu = menuBar()->addMenu(QStringLiteral("&History"));
    auto *backMenuAct = historyMenu->addAction(QStringLiteral("Back"), this, &BrowserWindow::onBack);
    backMenuAct->setShortcut(QKeySequence::Back);
    auto *fwdMenuAct = historyMenu->addAction(QStringLiteral("Forward"), this, &BrowserWindow::onForward);
    fwdMenuAct->setShortcut(QKeySequence::Forward);
}

void BrowserWindow::applyTheme() {
    const bool dark = isDarkUiActive();
    setStyleSheet(buildThemeStylesheet(dark, m_privateMode));
    updateToolbarIcons();
    rebuildExtensionsBar();
    for (int i = 0; i < m_tabBar->count(); ++i) {
        attachTabCloseButton(i);
    }
    for (const auto &entry : m_entries) {
        if (entry.settingsPage) {
            entry.settingsPage->setDarkTheme(dark);
        }
    }
}

void BrowserWindow::updateToolbarIcons() {
    const bool dark = isDarkUiActive();
    const QColor fg = dark ? QColor(0xFF, 0xFF, 0xFF) : QColor(0x1B, 0x15, 0x13);
    const QColor tabFg = dark ? QColor(0xE7, 0xE0, 0xDA) : QColor(0x1B, 0x15, 0x13);
    if (m_backBtn) m_backBtn->setIcon(HoodaIcons::back(fg));
    if (m_forwardBtn) m_forwardBtn->setIcon(HoodaIcons::forward(fg));
    if (m_reloadBtn) m_reloadBtn->setIcon(HoodaIcons::reload(fg));
    if (m_homeBtn) m_homeBtn->setIcon(HoodaIcons::home(fg));
    if (m_menuBtn) m_menuBtn->setIcon(HoodaIcons::menu(fg));
    if (m_newTabBtn) m_newTabBtn->setIcon(HoodaIcons::plus(tabFg));
    updateSecurityAndBookmarkBadges(m_currentDisplayUrl);
}

void BrowserWindow::attachTabCloseButton(int tabIndex) {
    if (!m_tabBar || tabIndex < 0 || tabIndex >= m_tabBar->count()) return;
    const bool dark = isDarkUiActive();
    const QColor fg = dark ? QColor(0xD6, 0xCF, 0xC9) : QColor(0x1B, 0x15, 0x13);
    auto *closeBtn = new QPushButton(m_tabBar);
    closeBtn->setObjectName(QStringLiteral("TabCloseBtn"));
    closeBtn->setIcon(HoodaIcons::close(fg));
    closeBtn->setIconSize(QSize(11, 11));
    closeBtn->setToolTip(QStringLiteral("Close tab"));
    closeBtn->setCursor(Qt::PointingHandCursor);
    connect(closeBtn, &QPushButton::clicked, this, [this, closeBtn]() {
        for (int i = 0; i < m_tabBar->count(); ++i) {
            if (m_tabBar->tabButton(i, QTabBar::RightSide) == closeBtn) {
                onTabCloseRequested(i);
                return;
            }
        }
    });
    m_tabBar->setTabButton(tabIndex, QTabBar::RightSide, closeBtn);
}

void BrowserWindow::rebuildBookmarksBar() {
    if (!m_bookmarksBar) return;
    auto &cfg = BrowserSettings::instance();
    m_bookmarksBar->setVisible(!m_privateMode && cfg.showBookmarksBar());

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
        btn->setToolTip(QStringLiteral("%1 (%2)").arg(ext.actionTitle.isEmpty() ? ext.name : ext.actionTitle, ext.version));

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

    const QColor fg = isDarkUiActive() ? QColor(0xFF, 0xFF, 0xFF) : QColor(0x1B, 0x15, 0x13);
    auto *mgrBtn = new QPushButton(m_extensionsBar);
    mgrBtn->setObjectName(QStringLiteral("NavBtn"));
    mgrBtn->setIcon(HoodaIcons::extensions(fg));
    mgrBtn->setIconSize(QSize(18, 18));
    mgrBtn->setFixedSize(32, 30);
    mgrBtn->setToolTip(QStringLiteral("Extensions"));
    mgrBtn->setCursor(Qt::PointingHandCursor);
    connect(mgrBtn, &QPushButton::clicked, this, [this]() {
        openSettingsTab(6);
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
    if (auto *proxy = KJSProxy::proxy(popupPart)) {
        if (auto *rt = proxy->nexusRuntime()) {
            rt->enableExtensionPopupApi(extId);
        }
    }
    popupPart->write(html);
    popupPart->end();

    if (anchor) {
        QPoint pos = anchor->mapToGlobal(QPoint(anchor->width() - dlg->width(), anchor->height() + 4));
        dlg->move(pos);
    }
    dlg->show();
}

void BrowserWindow::openSettingsTab(int sectionIndex) {
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].settingsPage) {
            m_tabBar->setCurrentIndex(i);
            if (sectionIndex >= 0) {
                m_entries[i].settingsPage->selectSection(sectionIndex);
            }
            return;
        }
    }

    auto *page = new SettingsPage(m_tabStack);
    page->setDarkTheme(isDarkUiActive());
    if (sectionIndex >= 0) {
        page->selectSection(sectionIndex);
    }
    connect(page, &SettingsPage::openUrlRequested, this, [this](const QString &url) {
        createTab(BrowserSettings::instance().resolveAddressInput(url));
    });
    connect(page, &SettingsPage::toggleDevToolsRequested, this, &BrowserWindow::onToggleDevTools);

    TabEntry entry;
    entry.settingsPage = page;
    entry.widget = page;
    entry.history.append(QUrl(QStringLiteral("about:settings")));
    entry.historyIndex = 0;
    m_entries.append(entry);

    m_tabStack->addWidget(page);
    int idx = m_tabBar->addTab(hoodaAppIcon(m_privateMode), QStringLiteral("Settings"));
    attachTabCloseButton(idx);
    m_tabBar->setCurrentIndex(idx);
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
    if (m_privateMode) {
        part->setPrivateBrowsing(true, m_privateNam);
    }
    part->setJScriptEnabled(cfg.javascriptEnabled());
    part->setJavaEnabled(false);
    part->setPluginsEnabled(false);
    part->setAutoloadImages(cfg.autoLoadImages());
    part->setZoomFactor(cfg.defaultZoomPercent());
    Hooda::GpuAccel::attachToView(part->view());

    TabEntry entry;
    entry.part = part;
    entry.widget = part->widget();
    m_entries.append(entry);

    m_tabStack->addWidget(part->widget());
    const QIcon tabIcon(m_privateMode ? QStringLiteral(":/hooda/brand/icon-private-512.png")
                                      : QStringLiteral(":/hooda/brand/icon-16.png"));
    int idx = m_tabBar->addTab(tabIcon, m_privateMode ? QStringLiteral("Private tab") : QStringLiteral("New tab"));
    attachTabCloseButton(idx);
    m_tabBar->setCurrentIndex(idx);

    connect(part, &KParts::Part::setWindowCaption, this, [this, part](const QString &caption) {
        int i = m_tabStack->indexOf(part->widget());
        if (i >= 0) {
            const QString clean = caption.isEmpty() ? QStringLiteral("New tab") : caption.left(28);
            m_tabBar->setTabText(i, clean);
            if (i == m_tabBar->currentIndex()) {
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
        if (Hooda::ExtensionManager::isExtensionInstallUrl(reqUrl)) {
            const QString fname = reqUrl.fileName().isEmpty() ? reqUrl.toDisplayString() : reqUrl.fileName();
            statusBar()->showMessage(QStringLiteral("Downloading %1 from %2 to review permissions...").arg(fname, reqUrl.host()));
            Hooda::ExtensionManager::instance().installFromUrl(reqUrl, true /*requireConfirmation*/);
            return;
        }
        if (bargs.newTab() || bargs.forcesNewWindow()) {
            createTab(reqUrl);
            return;
        }
        int i = m_tabStack->indexOf(part->widget());
        if (i >= 0 && i < m_entries.size() && !m_privateMode) {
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
                const QString s = actualUrl.toString();
                const bool hideInternal = (s == QLatin1String("about:blank") ||
                                           s == QLatin1String("about:hooda") ||
                                           s == QLatin1String("about:private"));
                m_urlBar->setText(hideInternal ? QString() : s);
                updateSecurityAndBookmarkBadges(actualUrl);
            }
            statusBar()->showMessage(QStringLiteral("Done"));
            updateSourceInspector();
        }
    });

    if (url.isValid() && !url.isEmpty()) {
        loadUrlInPart(part, url);
        const QString s = url.toString();
        const bool hideInternal = (s == QLatin1String("about:blank") ||
                                   s == QLatin1String("about:hooda") ||
                                   s == QLatin1String("about:private"));
        m_urlBar->setText(hideInternal ? QString() : s);
        updateSecurityAndBookmarkBadges(url);
        int i = m_tabStack->indexOf(part->widget());
        if (i >= 0 && i < m_entries.size() && !m_privateMode) {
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
    } else if (s == QLatin1String("about:private")) {
        part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
        loadPrivatePage(part);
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
    part->write(newTabHtml());
    part->end();
}

void BrowserWindow::loadPrivatePage(KHTMLPart *part) {
    if (!part) return;
    part->begin(QUrl(QStringLiteral("about:private")));
    part->write(privateTabHtml());
    part->end();
}

void BrowserWindow::loadBlankPage(KHTMLPart *part) {
    if (!part) return;
    part->begin(QUrl(QStringLiteral("about:blank")));
    part->write(QStringLiteral("<!DOCTYPE html><html><head><title>New tab</title></head><body></body></html>"));
    part->end();
}

KHTMLPart *BrowserWindow::currentPart() const {
    int idx = m_tabBar ? m_tabBar->currentIndex() : -1;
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
        createTab(url);
        return;
    }

    part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
    loadUrlInPart(part, url);

    const QString s = url.toString();
    const bool hideInternal = (s == QLatin1String("about:blank") ||
                               s == QLatin1String("about:hooda") ||
                               s == QLatin1String("about:private"));
    m_urlBar->setText(hideInternal ? QString() : s);
    updateSecurityAndBookmarkBadges(url);

    int idx = m_tabBar->currentIndex();
    if (idx >= 0 && idx < m_entries.size() && !m_privateMode) {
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
        m_tabStack->setCurrentIndex(index);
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
        const bool hideInternal = (txt == QLatin1String("about:blank") ||
                                   txt == QLatin1String("about:hooda") ||
                                   txt == QLatin1String("about:private"));
        m_urlBar->setText(hideInternal ? QString() : txt);
        updateSecurityAndBookmarkBadges(url);
        updateSourceInspector();
    }
    updateNavigationState();
}

void BrowserWindow::onTabCloseRequested(int index) {
    if (m_entries.size() <= 1) return;
    if (index >= 0 && index < m_entries.size()) {
        auto entry = m_entries[index];
        m_tabBar->removeTab(index);
        if (entry.widget) {
            m_tabStack->removeWidget(entry.widget);
        }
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
    int idx = m_tabBar->currentIndex();
    if (idx < 0 || idx >= m_entries.size()) return;
    auto &e = m_entries[idx];
    if (e.part && e.historyIndex > 0) {
        e.historyIndex--;
        const QUrl url = e.history[e.historyIndex];
        const QString s = url.toString();
        m_urlBar->setText(s == QLatin1String("about:hooda") || s == QLatin1String("about:blank") ? QString() : s);
        updateSecurityAndBookmarkBadges(url);
        e.part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
        loadUrlInPart(e.part, url);
    }
    updateNavigationState();
}

void BrowserWindow::onForward() {
    int idx = m_tabBar->currentIndex();
    if (idx < 0 || idx >= m_entries.size()) return;
    auto &e = m_entries[idx];
    if (e.part && e.historyIndex + 1 < e.history.size()) {
        e.historyIndex++;
        const QUrl url = e.history[e.historyIndex];
        const QString s = url.toString();
        m_urlBar->setText(s == QLatin1String("about:hooda") || s == QLatin1String("about:blank") ? QString() : s);
        updateSecurityAndBookmarkBadges(url);
        e.part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
        loadUrlInPart(e.part, url);
    }
    updateNavigationState();
}

void BrowserWindow::onHome() {
    const QUrl home = m_privateMode
        ? QUrl(QStringLiteral("about:private"))
        : BrowserSettings::instance().resolvedHomeUrl();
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
    appendConsoleLine(QStringLiteral("warn"), QStringLiteral("JavaScript runtime unavailable for this tab."));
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
    m_urlBar->setPlaceholderText(QStringLiteral("Search or enter address"));
}

// Brand Guidelines Page 12: "Brand colours never signal security. Warnings, certificate errors
// and permission prompts use standard red, amber and neutral, always with an icon and words."
void BrowserWindow::updateSecurityAndBookmarkBadges(const QUrl &url) {
    m_currentDisplayUrl = url;
    const bool dark = isDarkUiActive();
    const QColor neutralColor = dark ? QColor(0xD6, 0xCF, 0xC9) : QColor(0x57, 0x53, 0x4E);

    if (m_securityBtn) {
        const QString scheme = url.scheme().toLower();
        if (scheme == QLatin1String("https")) {
            m_securityBtn->setIcon(HoodaIcons::lock(neutralColor));
            m_securityBtn->setText(QString());
            m_securityBtn->setToolTip(QStringLiteral("Connection is secure — click to view SSL certificate"));
            m_securityBtn->setStyleSheet(QString());
        } else if (scheme == QLatin1String("http")) {
            const QColor amber(0xB4, 0x53, 0x09);
            m_securityBtn->setIcon(HoodaIcons::warning(amber));
            m_securityBtn->setText(QStringLiteral("Not secure"));
            m_securityBtn->setToolTip(QStringLiteral("Connection is not encrypted (HTTP) — click for details"));
            m_securityBtn->setStyleSheet(QStringLiteral("color: #B45309; font-weight: 600;"));
        } else {
            m_securityBtn->setIcon(HoodaIcons::info(neutralColor));
            m_securityBtn->setText(QString());
            m_securityBtn->setToolTip(QStringLiteral("Hooda page — click for details"));
            m_securityBtn->setStyleSheet(QString());
        }
    }
    if (m_bookmarkBtn) {
        const bool canBookmark = !url.isEmpty() && url.scheme() != QLatin1String("about");
        m_bookmarkBtn->setEnabled(canBookmark);
        const bool marked = canBookmark && BrowserSettings::instance().isBookmarked(url.toString());
        const QColor starColor = marked
            ? (dark ? QColor(0xD6, 0xA4, 0x69) : QColor(0x1B, 0x15, 0x13))
            : neutralColor;
        m_bookmarkBtn->setIcon(HoodaIcons::star(starColor, marked));
        m_bookmarkBtn->setToolTip(marked ? QStringLiteral("Remove bookmark") : QStringLiteral("Bookmark this page"));
    }
}

void BrowserWindow::onShowSslInfo() {
    const QUrl url = m_currentDisplayUrl;
    const QString scheme = url.scheme().toLower();
    const bool dark = isDarkUiActive();

    auto *dlg = new QDialog(this, Qt::Popup | Qt::FramelessWindowHint);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setFixedWidth(360);
    dlg->setStyleSheet(dark
        ? QStringLiteral("QDialog{background:#241D1A;color:#FFFFFF;border:1px solid #3A302B;border-radius:12px;}"
                         "QLabel{color:#FFFFFF;background:transparent;}"
                         "QLabel#Muted{color:#B5ACA6;font-size:12px;}"
                         "QPushButton{background:#382E29;color:#FFFFFF;border:none;border-radius:8px;padding:7px 12px;font-weight:600;}"
                         "QPushButton:hover{background:#4A3D37;}")
        : QStringLiteral("QDialog{background:#FFFFFF;color:#1B1513;border:1px solid #D6CCC0;border-radius:12px;}"
                         "QLabel{color:#1B1513;background:transparent;}"
                         "QLabel#Muted{color:#57534E;font-size:12px;}"
                         "QPushButton{background:#F4EDE4;color:#1B1513;border:1px solid #D6CCC0;border-radius:8px;padding:7px 12px;font-weight:600;}"
                         "QPushButton:hover{background:#E7DDD0;}"));

    auto *lay = new QVBoxLayout(dlg);
    lay->setContentsMargins(18, 16, 18, 16);
    lay->setSpacing(10);

    auto *title = new QLabel(dlg);
    title->setStyleSheet(QStringLiteral("font-size:15px;font-weight:600;"));
    auto *sub = new QLabel(dlg);
    sub->setObjectName(QStringLiteral("Muted"));
    sub->setWordWrap(true);

    if (scheme == QLatin1String("https")) {
        title->setText(QStringLiteral("Connection is secure"));
        sub->setText(QStringLiteral("Your connection to %1 is encrypted with TLS.").arg(url.host()));
    } else if (scheme == QLatin1String("http")) {
        title->setText(QStringLiteral("Connection is not secure"));
        title->setStyleSheet(QStringLiteral("font-size:15px;font-weight:600;color:#B45309;"));
        sub->setText(QStringLiteral("%1 is using unencrypted HTTP. Avoid entering passwords or sensitive data.").arg(url.host()));
    } else {
        title->setText(QStringLiteral("Hooda internal page"));
        sub->setText(url.isEmpty() ? QStringLiteral("Built-in Hooda page.") : url.toDisplayString());
    }
    lay->addWidget(title);
    lay->addWidget(sub);

    if (scheme == QLatin1String("https")) {
        const KIO::SslHostInfo ssl = KIO::TransferJob::sslInfoForHost(url.host());
        auto *certBox = new QFrame(dlg);
        certBox->setStyleSheet(dark
            ? QStringLiteral("QFrame{background:#1B1513;border:1px solid #382E29;border-radius:8px;}")
            : QStringLiteral("QFrame{background:#F4EDE4;border:1px solid #E5DCD0;border-radius:8px;}"));
        auto *cl = new QVBoxLayout(certBox);
        cl->setContentsMargins(12, 10, 12, 10);
        cl->setSpacing(5);

        auto addRow = [&](const QString &k, const QString &v) {
            if (v.isEmpty()) return;
            auto *lbl = new QLabel(QStringLiteral("<b>%1:</b> %2").arg(k.toHtmlEscaped(), v.toHtmlEscaped()), certBox);
            lbl->setWordWrap(true);
            lbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
            lbl->setStyleSheet(QStringLiteral("font-size:12px;"));
            cl->addWidget(lbl);
        };

        if (ssl.valid) {
            addRow(QStringLiteral("Protocol"), ssl.cipher.isEmpty() ? ssl.protocol : QStringLiteral("%1 · %2").arg(ssl.protocol, ssl.cipher));
            addRow(QStringLiteral("Issued to"), ssl.subjectOrg.isEmpty() ? ssl.subjectCN : QStringLiteral("%1 (%2)").arg(ssl.subjectCN, ssl.subjectOrg));
            addRow(QStringLiteral("Issued by"), ssl.issuerOrg.isEmpty() ? ssl.issuerCN : QStringLiteral("%1 (%2)").arg(ssl.issuerCN, ssl.issuerOrg));
            if (ssl.effectiveDate.isValid() && ssl.expiryDate.isValid()) {
                addRow(QStringLiteral("Valid"), QStringLiteral("%1 — %2")
                    .arg(ssl.effectiveDate.toLocalTime().toString(QStringLiteral("yyyy-MM-dd")),
                         ssl.expiryDate.toLocalTime().toString(QStringLiteral("yyyy-MM-dd"))));
            }
            addRow(QStringLiteral("SHA-256"), ssl.sha256Fingerprint);
        } else {
            auto *pending = new QLabel(QStringLiteral("Certificate details will appear once the TLS handshake completes."), certBox);
            pending->setWordWrap(true);
            pending->setObjectName(QStringLiteral("Muted"));
            cl->addWidget(pending);
        }
        lay->addWidget(certBox);
    }

    auto *clearBtn = new QPushButton(QStringLiteral("Clear session cookies"), dlg);
    connect(clearBtn, &QPushButton::clicked, this, [this, dlg]() {
        BrowserSettings::instance().clearCookies();
        statusBar()->showMessage(QStringLiteral("Session cookies cleared."), 3000);
        dlg->close();
    });
    lay->addWidget(clearBtn, 0, Qt::AlignLeft);

    if (m_securityBtn) {
        QPoint pos = m_securityBtn->mapToGlobal(QPoint(0, m_securityBtn->height() + 6));
        dlg->move(pos);
    }
    dlg->show();
}

void BrowserWindow::onShowBrowserMenu() {
    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);

    menu->addAction(QStringLiteral("New tab"), this, [this]() {
        createTab(m_privateMode ? QUrl(QStringLiteral("about:private"))
                                : BrowserSettings::instance().resolvedNewTabUrl());
    });
    menu->addAction(QStringLiteral("New private window"), this, []() {
        auto *pw = new BrowserWindow(QUrl(QStringLiteral("about:private")), true);
        pw->setAttribute(Qt::WA_DeleteOnClose);
        pw->show();
    });
    menu->addSeparator();
    menu->addAction(QStringLiteral("Bookmarks"), this, [this]() { openSettingsTab(5); });
    menu->addAction(QStringLiteral("Extensions"), this, [this]() { openSettingsTab(6); });
    menu->addAction(QStringLiteral("Developer tools"), this, &BrowserWindow::onToggleDevTools);
    menu->addAction(QStringLiteral("Developer settings"), this, [this]() { openSettingsTab(7); });
    menu->addSeparator();
    menu->addAction(QStringLiteral("Settings"), this, [this]() { openSettingsTab(0); });
    menu->addAction(QStringLiteral("About Hooda and updates"), this, [this]() { openSettingsTab(8); });

    if (m_menuBtn) {
        const QPoint pos = m_menuBtn->mapToGlobal(QPoint(m_menuBtn->width() - menu->sizeHint().width(), m_menuBtn->height() + 4));
        menu->popup(pos);
    } else {
        menu->popup(QCursor::pos());
    }
}

void BrowserWindow::updateNavigationState() {
    int idx = m_tabBar->currentIndex();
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
        m_sourceView->setPlainText(QStringLiteral("Settings page — no HTML source."));
        return;
    }
    DOM::HTMLDocument doc = p->htmlDocument();
    if (!doc.isNull() && !doc.documentElement().isNull()) {
        m_sourceView->setPlainText(p->documentSource());
    } else {
        m_sourceView->setPlainText(QStringLiteral("No document loaded."));
    }
}

} // namespace NeoNexus
