#include "SettingsPage.h"
#include "Settings.h"

#include <ExtensionManager.h>

#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace NeoNexus {

static QFrame *makeCard(QWidget *parent, const QString &title, const QString &subtitle = QString()) {
    auto *card = new QFrame(parent);
    card->setObjectName(QStringLiteral("SettingsCard"));
    auto *lay = new QVBoxLayout(card);
    lay->setContentsMargins(20, 18, 20, 18);
    lay->setSpacing(12);

    auto *hdr = new QLabel(title, card);
    hdr->setObjectName(QStringLiteral("CardTitle"));
    lay->addWidget(hdr);

    if (!subtitle.isEmpty()) {
        auto *sub = new QLabel(subtitle, card);
        sub->setObjectName(QStringLiteral("CardSubtitle"));
        sub->setWordWrap(true);
        lay->addWidget(sub);
    }
    return card;
}

static QScrollArea *wrapScrollable(QWidget *page, QWidget *parent) {
    page->setObjectName(QStringLiteral("SettingsSectionBody"));
    auto *scroll = new QScrollArea(parent);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(page);
    return scroll;
}

SettingsPage::SettingsPage(QWidget *parent) : QWidget(parent) {
    setObjectName(QStringLiteral("SettingsPageRoot"));

    auto *rootLay = new QHBoxLayout(this);
    rootLay->setContentsMargins(0, 0, 0, 0);
    rootLay->setSpacing(0);

    // Left Navigation Sidebar
    auto *sidebarWrap = new QFrame(this);
    sidebarWrap->setObjectName(QStringLiteral("SettingsSidebar"));
    sidebarWrap->setFixedWidth(235);
    auto *sideLay = new QVBoxLayout(sidebarWrap);
    sideLay->setContentsMargins(14, 20, 14, 16);
    sideLay->setSpacing(10);

    auto *brand = new QLabel(QStringLiteral("Hooda"), sidebarWrap);
    brand->setObjectName(QStringLiteral("SettingsBrand"));
    auto *brandSub = new QLabel(QStringLiteral("Hooda Browser · v0.3.0"), sidebarWrap);
    brandSub->setObjectName(QStringLiteral("SettingsBrandSub"));
    sideLay->addWidget(brand);
    sideLay->addWidget(brandSub);
    sideLay->addSpacing(8);

    m_sidebar = new QListWidget(sidebarWrap);
    m_sidebar->setObjectName(QStringLiteral("SettingsNavList"));
    m_sidebar->setFrameShape(QFrame::NoFrame);
    m_sidebar->addItem(QStringLiteral("  Appearance"));
    m_sidebar->addItem(QStringLiteral("  Home & New Tabs"));
    m_sidebar->addItem(QStringLiteral("  Search Engine"));
    m_sidebar->addItem(QStringLiteral("  NexusJS & Engine"));
    m_sidebar->addItem(QStringLiteral("  Privacy & Data"));
    m_sidebar->addItem(QStringLiteral("  Bookmarks"));
    m_sidebar->addItem(QStringLiteral("  Extensions"));
    m_sidebar->addItem(QStringLiteral("  About Hooda"));
    m_sidebar->setCurrentRow(0);
    sideLay->addWidget(m_sidebar, 1);

    m_savedToast = new QLabel(QStringLiteral("All changes saved"), sidebarWrap);
    m_savedToast->setObjectName(QStringLiteral("SavedToast"));
    m_savedToast->setVisible(false);
    sideLay->addWidget(m_savedToast);

    rootLay->addWidget(sidebarWrap);

    // Right Stacked Content
    m_stack = new QStackedWidget(this);
    m_stack->setObjectName(QStringLiteral("SettingsContent"));
    m_stack->addWidget(wrapScrollable(buildAppearanceSection(), m_stack));
    m_stack->addWidget(wrapScrollable(buildHomeAndTabsSection(), m_stack));
    m_stack->addWidget(wrapScrollable(buildSearchSection(), m_stack));
    m_stack->addWidget(wrapScrollable(buildEngineSection(), m_stack));
    m_stack->addWidget(wrapScrollable(buildPrivacySection(), m_stack));
    m_stack->addWidget(wrapScrollable(buildBookmarksSection(), m_stack));
    m_stack->addWidget(wrapScrollable(buildExtensionsSection(), m_stack));
    m_stack->addWidget(wrapScrollable(buildAboutSection(), m_stack));
    rootLay->addWidget(m_stack, 1);

    connect(m_sidebar, &QListWidget::currentRowChanged, m_stack, &QStackedWidget::setCurrentIndex);
    connect(&BrowserSettings::instance(), &BrowserSettings::bookmarksChanged,
            this, &SettingsPage::refreshBookmarksList);
    connect(&Hooda::ExtensionManager::instance(), &Hooda::ExtensionManager::extensionsChanged,
            this, &SettingsPage::refreshExtensionsList);

    syncFromSettings();
}

QWidget *SettingsPage::buildAppearanceSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("Appearance"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *themeCard = makeCard(w, QStringLiteral("Browser Theme"),
                               QStringLiteral("Switch between Hooda Slate Dark, Crisp Light, or System appearance."));
    auto *themeForm = new QFormLayout();
    themeForm->setSpacing(12);
    m_themeCombo = new QComboBox(themeCard);
    m_themeCombo->addItem(QStringLiteral("Hooda Dark (Recommended)"), static_cast<int>(BrowserSettings::ThemeMode::Dark));
    m_themeCombo->addItem(QStringLiteral("Crisp Light"), static_cast<int>(BrowserSettings::ThemeMode::Light));
    m_themeCombo->addItem(QStringLiteral("Follow System"), static_cast<int>(BrowserSettings::ThemeMode::System));
    themeForm->addRow(QStringLiteral("Color Theme:"), m_themeCombo);

    m_showBookmarksCheck = new QCheckBox(QStringLiteral("Show Bookmarks Bar below the address bar"), themeCard);
    themeForm->addRow(QString(), m_showBookmarksCheck);
    qobject_cast<QVBoxLayout *>(themeCard->layout())->addLayout(themeForm);
    lay->addWidget(themeCard);

    auto *zoomCard = makeCard(w, QStringLiteral("Page Zoom"),
                              QStringLiteral("Set the default zoom level applied to all tabs."));
    auto *zoomRow = new QHBoxLayout();
    m_zoomSlider = new QSlider(Qt::Horizontal, zoomCard);
    m_zoomSlider->setRange(50, 200);
    m_zoomSlider->setSingleStep(10);
    m_zoomSlider->setPageStep(10);
    m_zoomValueLabel = new QLabel(QStringLiteral("100%"), zoomCard);
    m_zoomValueLabel->setMinimumWidth(48);
    zoomRow->addWidget(m_zoomSlider, 1);
    zoomRow->addWidget(m_zoomValueLabel);
    qobject_cast<QVBoxLayout *>(zoomCard->layout())->addLayout(zoomRow);
    lay->addWidget(zoomCard);

    lay->addStretch();

    connect(m_themeCombo, &QComboBox::currentIndexChanged, this, &SettingsPage::saveAndNotify);
    connect(m_showBookmarksCheck, &QCheckBox::toggled, this, &SettingsPage::saveAndNotify);
    connect(m_zoomSlider, &QSlider::valueChanged, this, [this](int val) {
        int snapped = (val / 5) * 5;
        m_zoomValueLabel->setText(QString::number(snapped) + QLatin1Char('%'));
        saveAndNotify();
    });
    return w;
}

QWidget *SettingsPage::buildHomeAndTabsSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("Home & New Tabs"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *homeCard = makeCard(w, QStringLiteral("Startup & Home Page"),
                              QStringLiteral("Choose what opens when you launch Hooda or click the Home button."));
    auto *homeForm = new QFormLayout();
    homeForm->setSpacing(12);
    m_homeMode = new QComboBox(homeCard);
    m_homeMode->addItem(QStringLiteral("Hooda Dashboard"), static_cast<int>(BrowserSettings::PageMode::Welcome));
    m_homeMode->addItem(QStringLiteral("Blank Page"), static_cast<int>(BrowserSettings::PageMode::Blank));
    m_homeMode->addItem(QStringLiteral("Custom URL"), static_cast<int>(BrowserSettings::PageMode::Custom));
    m_homeCustom = new QLineEdit(homeCard);
    m_homeCustom->setPlaceholderText(QStringLiteral("https://example.com"));
    homeForm->addRow(QStringLiteral("On Startup / Home:"), m_homeMode);
    homeForm->addRow(QStringLiteral("Custom URL:"), m_homeCustom);
    qobject_cast<QVBoxLayout *>(homeCard->layout())->addLayout(homeForm);
    lay->addWidget(homeCard);

    auto *tabCard = makeCard(w, QStringLiteral("New Tab Behavior"),
                             QStringLiteral("Choose what opens whenever you click + or press Cmd+T."));
    auto *tabForm = new QFormLayout();
    tabForm->setSpacing(12);
    m_newTabMode = new QComboBox(tabCard);
    m_newTabMode->addItem(QStringLiteral("Hooda Dashboard"), static_cast<int>(BrowserSettings::PageMode::Welcome));
    m_newTabMode->addItem(QStringLiteral("Blank Page"), static_cast<int>(BrowserSettings::PageMode::Blank));
    m_newTabMode->addItem(QStringLiteral("Custom URL"), static_cast<int>(BrowserSettings::PageMode::Custom));
    m_newTabCustom = new QLineEdit(tabCard);
    m_newTabCustom->setPlaceholderText(QStringLiteral("https://example.com"));
    tabForm->addRow(QStringLiteral("New Tab Opens:"), m_newTabMode);
    tabForm->addRow(QStringLiteral("Custom URL:"), m_newTabCustom);
    qobject_cast<QVBoxLayout *>(tabCard->layout())->addLayout(tabForm);
    lay->addWidget(tabCard);

    lay->addStretch();

    connect(m_homeMode, &QComboBox::currentIndexChanged, this, [this]() { updateConditionalFields(); saveAndNotify(); });
    connect(m_homeCustom, &QLineEdit::editingFinished, this, &SettingsPage::saveAndNotify);
    connect(m_newTabMode, &QComboBox::currentIndexChanged, this, [this]() { updateConditionalFields(); saveAndNotify(); });
    connect(m_newTabCustom, &QLineEdit::editingFinished, this, &SettingsPage::saveAndNotify);
    return w;
}

QWidget *SettingsPage::buildSearchSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("Search Engine"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *card = makeCard(w, QStringLiteral("Address Bar Search"),
                          QStringLiteral("Typing keywords in the omnibox automatically searches with your selected engine."));
    auto *form = new QFormLayout();
    form->setSpacing(12);

    m_searchEngine = new QComboBox(card);
    for (const auto &p : BrowserSettings::searchEnginePresets()) {
        m_searchEngine->addItem(p.name, p.id);
    }
    m_searchCustom = new QLineEdit(card);
    m_searchCustom->setPlaceholderText(QStringLiteral("https://example.com/search?q=%s"));
    m_searchPreview = new QLabel(card);
    m_searchPreview->setObjectName(QStringLiteral("CardSubtitle"));
    m_searchPreview->setWordWrap(true);

    form->addRow(QStringLiteral("Default Search Engine:"), m_searchEngine);
    form->addRow(QStringLiteral("Custom Search URL (%s):"), m_searchCustom);
    form->addRow(QStringLiteral("Query Preview:"), m_searchPreview);
    qobject_cast<QVBoxLayout *>(card->layout())->addLayout(form);
    lay->addWidget(card);
    lay->addStretch();

    connect(m_searchEngine, &QComboBox::currentIndexChanged, this, [this]() {
        updateConditionalFields();
        saveAndNotify();
    });
    connect(m_searchCustom, &QLineEdit::editingFinished, this, &SettingsPage::saveAndNotify);
    return w;
}

QWidget *SettingsPage::buildEngineSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("NexusJS & Web Engine"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *jsCard = makeCard(w, QStringLiteral("JavaScript Runtime"),
                            QStringLiteral("Hooda includes NexusJS (powered by QuickJS-ng for full ES6–ES2024 support, async/await, Promises, and fetch) with zero V8, SpiderMonkey, or JavaScriptCore."));
    auto *form = new QFormLayout();
    form->setSpacing(12);

    m_jsEngineCombo = new QComboBox(jsCard);
    m_jsEngineCombo->addItem(QStringLiteral("NexusJS — QuickJS-ng (ES2023+ / ES2024 — Recommended)"), static_cast<int>(BrowserSettings::JsEngine::NexusJS));
    m_jsEngineCombo->addItem(QStringLiteral("Legacy KJS (Classic KHTML ES3/ES5)"), static_cast<int>(BrowserSettings::JsEngine::LegacyKJS));
    form->addRow(QStringLiteral("Active JS Engine:"), m_jsEngineCombo);

    m_jsEnabledCheck = new QCheckBox(QStringLiteral("Enable JavaScript execution on web pages"), jsCard);
    m_autoImagesCheck = new QCheckBox(QStringLiteral("Automatically download and display images"), jsCard);
    form->addRow(QString(), m_jsEnabledCheck);
    form->addRow(QString(), m_autoImagesCheck);
    qobject_cast<QVBoxLayout *>(jsCard->layout())->addLayout(form);
    lay->addWidget(jsCard);

    auto *archCard = makeCard(w, QStringLiteral("Engine Architecture Status"),
                              QStringLiteral("• Rendering Engine: Hooda Core (KHTML C++17 / Qt 6 — zero Gecko, WebKit, or Chromium)\n"
                                             "• Modern CSS: Custom Properties (var()), calc()/min()/max()/clamp(), Flexbox, CSS Compat Translator\n"
                                             "• JavaScript Engine: NexusJS (QuickJS-ng ES2023+ + live DOM, fetch, timers, storage)\n"
                                             "• Next Milestones: CSS Grid, WebExtensions Compatibility Layer, Multi-Process Tabs over IPC"));
    lay->addWidget(archCard);
    lay->addStretch();

    connect(m_jsEngineCombo, &QComboBox::currentIndexChanged, this, &SettingsPage::saveAndNotify);
    connect(m_jsEnabledCheck, &QCheckBox::toggled, this, &SettingsPage::saveAndNotify);
    connect(m_autoImagesCheck, &QCheckBox::toggled, this, &SettingsPage::saveAndNotify);
    return w;
}

QWidget *SettingsPage::buildPrivacySection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("Privacy & Browsing Data"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *card = makeCard(w, QStringLiteral("Site Data & Cookies"),
                          QStringLiteral("Clear cookies or persistent localStorage data stored by websites."));
    auto *btnRow = new QHBoxLayout();
    auto *clearCookiesBtn = new QPushButton(QStringLiteral("Clear All Cookies"), card);
    auto *clearStorageBtn = new QPushButton(QStringLiteral("Clear LocalStorage"), card);
    clearCookiesBtn->setObjectName(QStringLiteral("DangerButton"));
    clearStorageBtn->setObjectName(QStringLiteral("SecondaryButton"));
    btnRow->addWidget(clearCookiesBtn);
    btnRow->addWidget(clearStorageBtn);
    btnRow->addStretch();
    qobject_cast<QVBoxLayout *>(card->layout())->addLayout(btnRow);

    m_privacyStatus = new QLabel(card);
    m_privacyStatus->setObjectName(QStringLiteral("CardSubtitle"));
    qobject_cast<QVBoxLayout *>(card->layout())->addWidget(m_privacyStatus);
    lay->addWidget(card);
    lay->addStretch();

    connect(clearCookiesBtn, &QPushButton::clicked, this, [this]() {
        BrowserSettings::instance().clearCookies();
        m_privacyStatus->setText(QStringLiteral("✓ All session cookies have been cleared."));
    });
    connect(clearStorageBtn, &QPushButton::clicked, this, [this]() {
        BrowserSettings::instance().clearLocalStorage();
        m_privacyStatus->setText(QStringLiteral("✓ All website localStorage entries have been cleared."));
    });
    return w;
}

QWidget *SettingsPage::buildBookmarksSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("Bookmarks"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *card = makeCard(w, QStringLiteral("Saved Bookmarks"),
                          QStringLiteral("Click the ☆ star in the address bar on any site to save it here. Double-click an item to open it."));
    m_bookmarksList = new QListWidget(card);
    m_bookmarksList->setMinimumHeight(240);
    qobject_cast<QVBoxLayout *>(card->layout())->addWidget(m_bookmarksList);

    auto *btnRow = new QHBoxLayout();
    auto *openBtn = new QPushButton(QStringLiteral("Open Selected"), card);
    auto *delBtn = new QPushButton(QStringLiteral("Remove Selected"), card);
    delBtn->setObjectName(QStringLiteral("DangerButton"));
    btnRow->addWidget(openBtn);
    btnRow->addWidget(delBtn);
    btnRow->addStretch();
    qobject_cast<QVBoxLayout *>(card->layout())->addLayout(btnRow);
    lay->addWidget(card);
    lay->addStretch();

    connect(openBtn, &QPushButton::clicked, this, [this]() {
        if (auto *it = m_bookmarksList->currentItem()) {
            Q_EMIT openUrlRequested(it->data(Qt::UserRole).toString());
        }
    });
    connect(m_bookmarksList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        if (it) Q_EMIT openUrlRequested(it->data(Qt::UserRole).toString());
    });
    connect(delBtn, &QPushButton::clicked, this, [this]() {
        if (auto *it = m_bookmarksList->currentItem()) {
            BrowserSettings::instance().removeBookmark(it->data(Qt::UserRole).toString());
        }
    });

    refreshBookmarksList();
    return w;
}

QWidget *SettingsPage::buildExtensionsSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("Extensions"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *installCard = makeCard(
        w, QStringLiteral("Hooda WebExtensions Engine (Chrome & Firefox MV2 / MV3)"),
        QStringLiteral("Install unpacked folders or packaged Chrome (.crx / .zip) and Firefox (.xpi / .zip) extensions. "
                       "Content scripts, injected CSS, toolbar popups, chrome.*/browser.* storage/runtime/tabs APIs, "
                       "and declarativeNetRequest ad/tracker blocking run natively on Hooda."));

    auto *btnRow = new QHBoxLayout();
    auto *loadUnpackedBtn = new QPushButton(QStringLiteral("Load Unpacked Folder..."), installCard);
    auto *installPkgBtn = new QPushButton(QStringLiteral("Install Package (.zip / .xpi / .crx)..."), installCard);
    installPkgBtn->setObjectName(QStringLiteral("SecondaryButton"));
    btnRow->addWidget(loadUnpackedBtn);
    btnRow->addWidget(installPkgBtn);
    btnRow->addStretch();
    qobject_cast<QVBoxLayout *>(installCard->layout())->addLayout(btnRow);

    m_extensionsStatus = new QLabel(QString(), installCard);
    m_extensionsStatus->setObjectName(QStringLiteral("CardSubtitle"));
    m_extensionsStatus->setWordWrap(true);
    qobject_cast<QVBoxLayout *>(installCard->layout())->addWidget(m_extensionsStatus);
    lay->addWidget(installCard);

    auto *listCard = makeCard(w, QStringLiteral("Installed Extensions"),
                              QStringLiteral("Select an extension below to enable, disable, or remove it."));
    m_extensionsList = new QListWidget(listCard);
    m_extensionsList->setMinimumHeight(230);
    qobject_cast<QVBoxLayout *>(listCard->layout())->addWidget(m_extensionsList);

    auto *actionRow = new QHBoxLayout();
    auto *toggleBtn = new QPushButton(QStringLiteral("Enable / Disable"), listCard);
    auto *removeBtn = new QPushButton(QStringLiteral("Remove Extension"), listCard);
    removeBtn->setObjectName(QStringLiteral("DangerButton"));
    actionRow->addWidget(toggleBtn);
    actionRow->addWidget(removeBtn);
    actionRow->addStretch();
    qobject_cast<QVBoxLayout *>(listCard->layout())->addLayout(actionRow);
    lay->addWidget(listCard);
    lay->addStretch();

    connect(loadUnpackedBtn, &QPushButton::clicked, this, [this]() {
        const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Select Unpacked Extension Folder"));
        if (dir.isEmpty()) return;
        QString err;
        const QString id = Hooda::ExtensionManager::instance().installFromFolder(dir, false, &err);
        if (id.isEmpty()) {
            m_extensionsStatus->setText(QStringLiteral("Install failed: %1").arg(err));
        } else {
            m_extensionsStatus->setText(QStringLiteral("Loaded unpacked extension '%1'.").arg(id));
        }
    });

    connect(installPkgBtn, &QPushButton::clicked, this, [this]() {
        const QString pkg = QFileDialog::getOpenFileName(
            this, QStringLiteral("Install Chrome / Firefox Extension"), QString(),
            QStringLiteral("WebExtensions (*.zip *.xpi *.crx);;All Files (*)"));
        if (pkg.isEmpty()) return;
        QString err;
        const QString id = Hooda::ExtensionManager::instance().installFromPackage(pkg, &err);
        if (id.isEmpty()) {
            m_extensionsStatus->setText(QStringLiteral("Install failed: %1").arg(err));
        } else {
            m_extensionsStatus->setText(QStringLiteral("Installed extension package '%1'.").arg(id));
        }
    });

    connect(toggleBtn, &QPushButton::clicked, this, [this]() {
        if (auto *it = m_extensionsList->currentItem()) {
            const QString id = it->data(Qt::UserRole).toString();
            if (const auto *ext = Hooda::ExtensionManager::instance().findById(id)) {
                Hooda::ExtensionManager::instance().setExtensionEnabled(id, !ext->enabled);
            }
        }
    });

    connect(removeBtn, &QPushButton::clicked, this, [this]() {
        if (auto *it = m_extensionsList->currentItem()) {
            const QString id = it->data(Qt::UserRole).toString();
            Hooda::ExtensionManager::instance().removeExtension(id);
            m_extensionsStatus->setText(QStringLiteral("Removed extension '%1'.").arg(id));
        }
    });

    refreshExtensionsList();
    return w;
}

void SettingsPage::selectSection(int index) {
    if (m_sidebar && index >= 0 && index < m_sidebar->count()) {
        m_sidebar->setCurrentRow(index);
    }
}

void SettingsPage::refreshExtensionsList() {
    if (!m_extensionsList) return;
    m_extensionsList->clear();
    const auto exts = Hooda::ExtensionManager::instance().extensions();
    for (const auto &ext : exts) {
        const QString state = ext.enabled ? QStringLiteral("ON") : QStringLiteral("OFF");
        const QString perms = ext.permissions.isEmpty()
            ? QStringLiteral("none")
            : ext.permissions.join(QStringLiteral(", "));
        const QString label = QStringLiteral("[%1] %2  v%3  (MV%4)  ·  Scripts: %5  ·  Block rules: %6  ·  Perms: %7")
            .arg(state, ext.name, ext.version, QString::number(ext.manifestVersion),
                 QString::number(ext.contentScripts.size()),
                 QString::number(ext.blockRules.size()), perms);
        auto *item = new QListWidgetItem(label);
        item->setData(Qt::UserRole, ext.id);
        m_extensionsList->addItem(item);
    }
    if (m_extensionsStatus && m_extensionsStatus->text().isEmpty()) {
        m_extensionsStatus->setText(QStringLiteral("%1 extension(s) installed · %2 network request(s) blocked this session.")
            .arg(exts.size())
            .arg(Hooda::ExtensionManager::instance().totalBlockedCount()));
    }
}

QWidget *SettingsPage::buildAboutSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("About Hooda"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *card = makeCard(w, QStringLiteral("Hooda Browser v0.3.0"),
                          QStringLiteral("An independent, open-source C++17 web browser and rendering engine built on KHTML + Qt 6 + QuickJS-ng.\n\n"
                                         "Strictly zero Gecko, zero WebKit, zero Chromium/Blink, and zero KDE Frameworks."));
    auto *ghBtn = new QPushButton(QStringLiteral("Open GitHub Repository (ShalalaX/neo-nexus)"), card);
    qobject_cast<QVBoxLayout *>(card->layout())->addWidget(ghBtn, 0, Qt::AlignLeft);
    connect(ghBtn, &QPushButton::clicked, this, [this]() {
        Q_EMIT openUrlRequested(QStringLiteral("https://github.com/ShalalaX/neo-nexus"));
    });
    lay->addWidget(card);
    lay->addStretch();
    return w;
}

void SettingsPage::refreshBookmarksList() {
    if (!m_bookmarksList) return;
    m_bookmarksList->clear();
    for (const auto &bm : BrowserSettings::instance().bookmarks()) {
        auto *item = new QListWidgetItem(QStringLiteral("%1   —   %2").arg(bm.title, bm.url));
        item->setData(Qt::UserRole, bm.url);
        m_bookmarksList->addItem(item);
    }
}

void SettingsPage::syncFromSettings() {
    m_loading = true;
    auto &cfg = BrowserSettings::instance();

    m_themeCombo->setCurrentIndex(static_cast<int>(cfg.themeMode()));
    m_showBookmarksCheck->setChecked(cfg.showBookmarksBar());
    m_zoomSlider->setValue(cfg.defaultZoomPercent());
    m_zoomValueLabel->setText(QString::number(cfg.defaultZoomPercent()) + QLatin1Char('%'));

    m_homeMode->setCurrentIndex(static_cast<int>(cfg.homePageMode()));
    m_homeCustom->setText(cfg.homePageCustomUrl());
    m_newTabMode->setCurrentIndex(static_cast<int>(cfg.newTabMode()));
    m_newTabCustom->setText(cfg.newTabCustomUrl());

    const auto presets = BrowserSettings::searchEnginePresets();
    int idx = 0;
    for (int i = 0; i < presets.size(); ++i) {
        if (presets[i].id == cfg.searchEngineId()) idx = i;
    }
    m_searchEngine->setCurrentIndex(idx);
    m_searchCustom->setText(cfg.customSearchTemplate());

    m_jsEngineCombo->setCurrentIndex(static_cast<int>(cfg.jsEngine()));
    m_jsEnabledCheck->setChecked(cfg.javascriptEnabled());
    m_autoImagesCheck->setChecked(cfg.autoLoadImages());

    updateConditionalFields();
    m_loading = false;
}

void SettingsPage::updateConditionalFields() {
    m_homeCustom->setEnabled(m_homeMode->currentData().toInt() == static_cast<int>(BrowserSettings::PageMode::Custom));
    m_newTabCustom->setEnabled(m_newTabMode->currentData().toInt() == static_cast<int>(BrowserSettings::PageMode::Custom));
    m_searchCustom->setEnabled(m_searchEngine->currentData().toString() == QLatin1String("custom"));

    auto &cfg = BrowserSettings::instance();
    QString preview = cfg.resolveAddressInput(QStringLiteral("hooda browser")).toString();
    if (m_searchPreview) {
        m_searchPreview->setText(preview);
    }
}

void SettingsPage::saveAndNotify() {
    if (m_loading) return;
    auto &cfg = BrowserSettings::instance();
    cfg.setThemeMode(static_cast<BrowserSettings::ThemeMode>(m_themeCombo->currentData().toInt()));
    cfg.setShowBookmarksBar(m_showBookmarksCheck->isChecked());
    cfg.setDefaultZoomPercent((m_zoomSlider->value() / 5) * 5);

    cfg.setHomePageMode(static_cast<BrowserSettings::PageMode>(m_homeMode->currentData().toInt()));
    cfg.setHomePageCustomUrl(m_homeCustom->text().trimmed());
    cfg.setNewTabMode(static_cast<BrowserSettings::PageMode>(m_newTabMode->currentData().toInt()));
    cfg.setNewTabCustomUrl(m_newTabCustom->text().trimmed());

    cfg.setSearchEngineId(m_searchEngine->currentData().toString());
    cfg.setCustomSearchTemplate(m_searchCustom->text().trimmed());

    cfg.setJsEngine(static_cast<BrowserSettings::JsEngine>(m_jsEngineCombo->currentData().toInt()));
    cfg.setJavascriptEnabled(m_jsEnabledCheck->isChecked());
    cfg.setAutoLoadImages(m_autoImagesCheck->isChecked());

    cfg.save();
    updateConditionalFields();

    if (m_savedToast) {
        m_savedToast->setVisible(true);
        QTimer::singleShot(1800, m_savedToast, [this]() {
            if (m_savedToast) m_savedToast->setVisible(false);
        });
    }
}

} // namespace NeoNexus
