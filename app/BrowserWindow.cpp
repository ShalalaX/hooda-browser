#include "BrowserWindow.h"
#include "Settings.h"
#include "SettingsDialog.h"

#include <khtml_part.h>
#include <khtmlview.h>
#include <dom/html_document.h>
#include <dom/dom_element.h>

#include <QAction>
#include <QDockWidget>
#include <QFileInfo>
#include <QKeySequence>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QToolBar>

namespace NeoNexus {

static QString welcomeHtml() {
    return QStringLiteral(R"HTML(<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<title>Neo Nexus — Welcome</title>
<style>
body {
    margin: 0;
    padding: 40px 24px;
    font-family: -apple-system, Helvetica, Arial, sans-serif;
    background-color: #0f172a;
    color: #e2e8f0;
    line-height: 1.6;
}
.card {
    max-width: 760px;
    margin: 0 auto;
    background-color: #1e293b;
    border: 1px solid #334155;
    padding: 32px;
}
h1 {
    margin-top: 0;
    color: #38bdf8;
    font-size: 32px;
}
.badge {
    display: inline-block;
    background-color: #0284c7;
    color: #ffffff;
    padding: 4px 10px;
    font-size: 12px;
    font-weight: bold;
    margin-right: 8px;
}
.search-box {
    margin: 22px 0;
    padding: 16px;
    background-color: #0f172a;
    border: 1px solid #334155;
}
.search-box input[type="text"] {
    width: 72%;
    padding: 8px 10px;
    font-size: 15px;
}
.search-box input[type="submit"] {
    padding: 8px 16px;
    font-size: 15px;
}
.grid {
    width: 100%;
    border-collapse: collapse;
    margin-top: 20px;
}
.grid td, .grid th {
    border: 1px solid #334155;
    padding: 10px 12px;
    text-align: left;
}
.grid th {
    background-color: #0f172a;
    color: #7dd3fc;
}
#js-status {
    margin-top: 20px;
    padding: 12px 16px;
    background-color: #064e3b;
    border: 1px solid #10b981;
    color: #a7f3d0;
    font-weight: bold;
}
a { color: #38bdf8; }
</style>
</head>
<body>
<div class="card">
    <span class="badge">NEO NEXUS 0.1</span>
    <span class="badge">KHTML + QT 6</span>
    <span class="badge">ZERO GECKO / ZERO CHROMIUM</span>
    <h1>Neo Nexus Browser Engine</h1>
    <p>An independent, open-source C++17 web engine continuing the legacy of <strong>KHTML</strong>—decoupled from KDE Frameworks and running natively on Qt 6.</p>
    <div class="search-box">
        <form action="https://html.duckduckgo.com/html/" method="get">
            <input type="text" name="q" placeholder="Search the web with DuckDuckGo..." />
            <input type="submit" value="Search" />
        </form>
    </div>
    <table class="grid">
        <tr><th>Subsystem</th><th>Status</th></tr>
        <tr><td>HTML / DOM / CSS / SVG Renderer</td><td>Active (KHTML C++17 / Qt 6)</td></tr>
        <tr><td>Networking &amp; TLS</td><td>Active (Qt 6 QNetworkAccessManager)</td></tr>
        <tr><td>JavaScript Engine</td><td>Active (KJS baseline; QuickJS-ng Phase 2)</td></tr>
    </table>
    <div id="js-status">JavaScript check pending...</div>
    <p style="margin-top: 20px;">Type a URL or search query in the address bar above, or open <strong>Settings</strong> (<code>Cmd+,</code>) to customize your search engine and new tab behavior.</p>
</div>
<script>
var el = document.getElementById("js-status");
if (el) {
    el.innerHTML = "JavaScript Engine Active — DOM manipulation verified! (2 + 2 = " + (2 + 2) + ")";
}
</script>
</body>
</html>
)HTML");
}

BrowserWindow::BrowserWindow(const QUrl &initialUrl, QWidget *parent) : QMainWindow(parent) {
    setupUi();
    setupMenus();
    connect(&BrowserSettings::instance(), &BrowserSettings::settingsChanged,
            this, &BrowserWindow::applySettingsToTabs);
    createTab(initialUrl.isValid() && !initialUrl.isEmpty()
                  ? initialUrl
                  : BrowserSettings::instance().resolvedHomeUrl());
}

void BrowserWindow::setupUi() {
    setWindowTitle(QStringLiteral("Neo Nexus"));
    resize(1180, 820);

    auto *tb = addToolBar(QStringLiteral("Navigation"));
    tb->setMovable(false);

    m_backAct = tb->addAction(QStringLiteral("←"), this, &BrowserWindow::onBack);
    m_forwardAct = tb->addAction(QStringLiteral("→"), this, &BrowserWindow::onForward);
    m_reloadAct = tb->addAction(QStringLiteral("↻"), this, &BrowserWindow::onReload);
    m_stopAct = tb->addAction(QStringLiteral("✕"), this, &BrowserWindow::onStop);
    tb->addAction(QStringLiteral("Home"), this, &BrowserWindow::onHome);

    m_urlBar = new QLineEdit(this);
    m_urlBar->setClearButtonEnabled(true);
    updateUrlPlaceholder();
    connect(m_urlBar, &QLineEdit::returnPressed, this, &BrowserWindow::onAddressEntered);
    tb->addWidget(m_urlBar);

    tb->addAction(QStringLiteral("+ Tab"), this, [this]() {
        createTab(BrowserSettings::instance().resolvedNewTabUrl());
    });
    tb->addAction(QStringLiteral("Source"), this, &BrowserWindow::onToggleSource);
    tb->addAction(QStringLiteral("⚙ Settings"), this, &BrowserWindow::onOpenSettings);

    m_tabs = new QTabWidget(this);
    m_tabs->setTabsClosable(true);
    m_tabs->setDocumentMode(true);
    connect(m_tabs, &QTabWidget::currentChanged, this, &BrowserWindow::onTabChanged);
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, &BrowserWindow::onTabCloseRequested);
    setCentralWidget(m_tabs);

    m_progress = new QProgressBar(this);
    m_progress->setMaximumWidth(160);
    m_progress->setRange(0, 100);
    m_progress->setVisible(false);
    statusBar()->addPermanentWidget(m_progress);
    statusBar()->showMessage(QStringLiteral("Neo Nexus ready"));

    m_sourceDock = new QDockWidget(QStringLiteral("Page Source / DOM"), this);
    m_sourceView = new QPlainTextEdit(m_sourceDock);
    m_sourceView->setReadOnly(true);
    m_sourceDock->setWidget(m_sourceView);
    addDockWidget(Qt::BottomDockWidgetArea, m_sourceDock);
    m_sourceDock->hide();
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
    auto *srcAct = viewMenu->addAction(QStringLiteral("Toggle Page Source"), this, &BrowserWindow::onToggleSource);
    srcAct->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_U));

    auto *historyMenu = menuBar()->addMenu(QStringLiteral("&History"));
    auto *backMenuAct = historyMenu->addAction(QStringLiteral("Back"), this, &BrowserWindow::onBack);
    backMenuAct->setShortcut(QKeySequence::Back);
    auto *fwdMenuAct = historyMenu->addAction(QStringLiteral("Forward"), this, &BrowserWindow::onForward);
    fwdMenuAct->setShortcut(QKeySequence::Forward);
}

KHTMLPart *BrowserWindow::createTab(const QUrl &url) {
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
            m_tabs->setTabText(i, caption.isEmpty() ? QStringLiteral("Neo Nexus") : caption.left(32));
            if (i == m_tabs->currentIndex()) {
                setWindowTitle(caption.isEmpty() ? QStringLiteral("Neo Nexus") : caption + QStringLiteral(" — Neo Nexus"));
            }
        }
    });

    connect(part, &KHTMLPart::onURL, this, [this](const QString &hovered) {
        statusBar()->showMessage(hovered.isEmpty() ? QStringLiteral("Ready") : hovered);
    });

    connect(part->browserExtension(), &KParts::BrowserExtension::openUrlRequest,
            this, [this, part](const QUrl &reqUrl, const KParts::OpenUrlArguments &, const KParts::BrowserArguments &bargs) {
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
        if (part == currentPart()) {
            const QUrl actualUrl = part->url();
            if (actualUrl.isValid() && !actualUrl.isEmpty()) {
                m_urlBar->setText(actualUrl.toString());
            }
            statusBar()->showMessage(QStringLiteral("Done"));
            updateSourceInspector();
        }
    });

    if (url.isValid() && !url.isEmpty()) {
        loadUrlInPart(part, url);
        m_urlBar->setText(url.toString() == QLatin1String("about:blank") ? QString() : url.toString());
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
    if (s == QLatin1String("about:neonexus")) {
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
    part->begin(QUrl(QStringLiteral("about:neonexus")));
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
    KHTMLPart *part = currentPart();
    if (!part) return;

    const QUrl url = BrowserSettings::instance().resolveAddressInput(input);
    if (!url.isValid() || url.isEmpty()) return;

    part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
    loadUrlInPart(part, url);

    m_urlBar->setText(url.toString() == QLatin1String("about:blank") ? QString() : url.toString());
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
        QString txt;
        if (e.historyIndex >= 0 && e.historyIndex < e.history.size()) {
            txt = e.history[e.historyIndex].toString();
        } else if (e.part) {
            txt = e.part->url().toString();
        }
        m_urlBar->setText(txt == QLatin1String("about:blank") ? QString() : txt);
        updateSourceInspector();
    }
    updateNavigationState();
}

void BrowserWindow::onTabCloseRequested(int index) {
    if (m_entries.size() <= 1) return;
    if (index >= 0 && index < m_entries.size()) {
        KHTMLPart *p = m_entries[index].part;
        m_tabs->removeTab(index);
        m_entries.removeAt(index);
        delete p;
    }
    updateNavigationState();
}

void BrowserWindow::onReload() {
    if (auto *p = currentPart()) {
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
    if (e.historyIndex > 0) {
        e.historyIndex--;
        const QUrl url = e.history[e.historyIndex];
        m_urlBar->setText(url.toString() == QLatin1String("about:blank") ? QString() : url.toString());
        e.part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
        loadUrlInPart(e.part, url);
    }
    updateNavigationState();
}

void BrowserWindow::onForward() {
    int idx = m_tabs->currentIndex();
    if (idx < 0 || idx >= m_entries.size()) return;
    auto &e = m_entries[idx];
    if (e.historyIndex + 1 < e.history.size()) {
        e.historyIndex++;
        const QUrl url = e.history[e.historyIndex];
        m_urlBar->setText(url.toString() == QLatin1String("about:blank") ? QString() : url.toString());
        e.part->browserExtension()->setBrowserArguments(KParts::BrowserArguments());
        loadUrlInPart(e.part, url);
    }
    updateNavigationState();
}

void BrowserWindow::onHome() {
    const QUrl home = BrowserSettings::instance().resolvedHomeUrl();
    navigateTo(home.toString());
}

void BrowserWindow::onToggleSource() {
    if (m_sourceDock->isVisible()) {
        m_sourceDock->hide();
    } else {
        updateSourceInspector();
        m_sourceDock->show();
    }
}

void BrowserWindow::onOpenSettings() {
    SettingsDialog dlg(this);
    dlg.exec();
}

void BrowserWindow::applySettingsToTabs() {
    const auto &cfg = BrowserSettings::instance();
    updateUrlPlaceholder();
    for (const auto &e : m_entries) {
        if (e.part) {
            e.part->setJScriptEnabled(cfg.javascriptEnabled());
            e.part->setAutoloadImages(cfg.autoLoadImages());
            e.part->setZoomFactor(cfg.defaultZoomPercent());
        }
    }
}

void BrowserWindow::updateUrlPlaceholder() {
    if (!m_urlBar) return;
    m_urlBar->setPlaceholderText(
        QStringLiteral("Search with %1 or enter URL...").arg(BrowserSettings::instance().activeSearchEngineName()));
}

void BrowserWindow::updateNavigationState() {
    int idx = m_tabs ? m_tabs->currentIndex() : -1;
    bool canBack = false, canFwd = false;
    if (idx >= 0 && idx < m_entries.size()) {
        canBack = m_entries[idx].historyIndex > 0;
        canFwd = m_entries[idx].historyIndex + 1 < m_entries[idx].history.size();
    }
    if (m_backAct) m_backAct->setEnabled(canBack);
    if (m_forwardAct) m_forwardAct->setEnabled(canFwd);
}

void BrowserWindow::updateSourceInspector() {
    if (!m_sourceView) return;
    if (auto *p = currentPart()) {
        m_sourceView->setPlainText(p->documentSource());
    }
}

} // namespace NeoNexus
