#include "SettingsPage.h"
#include "GpuAccel.h"
#include "Settings.h"

#include <ExtensionManager.h>
#include <kio/jobclasses.h>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPixmap>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QVersionNumber>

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

    // Left Navigation Sidebar — drawn wordmark (never typed in a font, Brand Guidelines Page 6)
    auto *sidebarWrap = new QFrame(this);
    sidebarWrap->setObjectName(QStringLiteral("SettingsSidebar"));
    sidebarWrap->setFixedWidth(240);
    auto *sideLay = new QVBoxLayout(sidebarWrap);
    sideLay->setContentsMargins(18, 24, 18, 18);
    sideLay->setSpacing(8);

    m_brandWordmark = new QLabel(sidebarWrap);
    m_brandWordmark->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_brandWordmark->setContentsMargins(6, 4, 6, 4); // clear space around drawn wordmark
    setDarkTheme(false);

    auto *brandSub = new QLabel(QStringLiteral("Version 0.3.0"), sidebarWrap);
    brandSub->setObjectName(QStringLiteral("SettingsBrandSub"));
    brandSub->setContentsMargins(6, 0, 0, 6);
    sideLay->addWidget(m_brandWordmark);
    sideLay->addWidget(brandSub);
    sideLay->addSpacing(6);

    m_sidebar = new QListWidget(sidebarWrap);
    m_sidebar->setObjectName(QStringLiteral("SettingsNavList"));
    m_sidebar->setFrameShape(QFrame::NoFrame);
    m_sidebar->addItem(QStringLiteral("Appearance"));
    m_sidebar->addItem(QStringLiteral("Home and new tabs"));
    m_sidebar->addItem(QStringLiteral("Search engine"));
    m_sidebar->addItem(QStringLiteral("Engine and JavaScript"));
    m_sidebar->addItem(QStringLiteral("Privacy and data"));
    m_sidebar->addItem(QStringLiteral("Bookmarks"));
    m_sidebar->addItem(QStringLiteral("Extensions"));
    m_sidebar->addItem(QStringLiteral("Developer"));
    m_sidebar->addItem(QStringLiteral("About Hooda"));
    m_sidebar->setCurrentRow(0);
    sideLay->addWidget(m_sidebar, 1);

    m_savedToast = new QLabel(QStringLiteral("Changes saved"), sidebarWrap);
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
    m_stack->addWidget(wrapScrollable(buildDeveloperSection(), m_stack));
    m_stack->addWidget(wrapScrollable(buildAboutSection(), m_stack));
    rootLay->addWidget(m_stack, 1);

    connect(m_sidebar, &QListWidget::currentRowChanged, m_stack, &QStackedWidget::setCurrentIndex);
    connect(&BrowserSettings::instance(), &BrowserSettings::bookmarksChanged,
            this, &SettingsPage::refreshBookmarksList);
    connect(&Hooda::ExtensionManager::instance(), &Hooda::ExtensionManager::extensionsChanged,
            this, &SettingsPage::refreshExtensionsList);

    syncFromSettings();
}

void SettingsPage::setDarkTheme(bool dark) {
    if (!m_brandWordmark) return;
    const QString res = dark
        ? QStringLiteral(":/hooda/brand/wordmark-on-dark.png")
        : QStringLiteral(":/hooda/brand/wordmark-on-light.png");
    QPixmap pm(res);
    if (!pm.isNull()) {
        m_brandWordmark->setPixmap(pm.scaledToHeight(28, Qt::SmoothTransformation));
    }
}

QWidget *SettingsPage::buildAppearanceSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("Appearance"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *themeCard = makeCard(w, QStringLiteral("Browser theme"),
                               QStringLiteral("Choose between Hooda teal and white, warm black dark mode, or your system theme."));
    auto *themeForm = new QFormLayout();
    themeForm->setSpacing(12);
    m_themeCombo = new QComboBox(themeCard);
    m_themeCombo->addItem(QStringLiteral("Hooda (teal and white)"), static_cast<int>(BrowserSettings::ThemeMode::Light));
    m_themeCombo->addItem(QStringLiteral("Dark (warm black)"), static_cast<int>(BrowserSettings::ThemeMode::Dark));
    m_themeCombo->addItem(QStringLiteral("Match system"), static_cast<int>(BrowserSettings::ThemeMode::System));
    themeForm->addRow(QStringLiteral("Theme:"), m_themeCombo);

    m_showBookmarksCheck = new QCheckBox(QStringLiteral("Show bookmarks bar below the address bar"), themeCard);
    themeForm->addRow(QString(), m_showBookmarksCheck);
    qobject_cast<QVBoxLayout *>(themeCard->layout())->addLayout(themeForm);
    lay->addWidget(themeCard);

    auto *zoomCard = makeCard(w, QStringLiteral("Page zoom"),
                              QStringLiteral("Default zoom level applied to all tabs."));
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

    auto *title = new QLabel(QStringLiteral("Home and new tabs"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *homeCard = makeCard(w, QStringLiteral("Startup and home page"),
                              QStringLiteral("Choose what opens when you launch Hooda or select the home button."));
    auto *homeForm = new QFormLayout();
    homeForm->setSpacing(12);
    m_homeMode = new QComboBox(homeCard);
    m_homeMode->addItem(QStringLiteral("Hooda new tab page"), static_cast<int>(BrowserSettings::PageMode::Welcome));
    m_homeMode->addItem(QStringLiteral("Blank page"), static_cast<int>(BrowserSettings::PageMode::Blank));
    m_homeMode->addItem(QStringLiteral("Custom web address"), static_cast<int>(BrowserSettings::PageMode::Custom));
    m_homeCustom = new QLineEdit(homeCard);
    m_homeCustom->setPlaceholderText(QStringLiteral("https://example.com"));
    homeForm->addRow(QStringLiteral("Home page:"), m_homeMode);
    homeForm->addRow(QStringLiteral("Custom URL:"), m_homeCustom);
    qobject_cast<QVBoxLayout *>(homeCard->layout())->addLayout(homeForm);
    lay->addWidget(homeCard);

    auto *tabCard = makeCard(w, QStringLiteral("New tabs"),
                             QStringLiteral("Choose what appears when you open a new tab."));
    auto *tabForm = new QFormLayout();
    tabForm->setSpacing(12);
    m_newTabMode = new QComboBox(tabCard);
    m_newTabMode->addItem(QStringLiteral("Hooda new tab page"), static_cast<int>(BrowserSettings::PageMode::Welcome));
    m_newTabMode->addItem(QStringLiteral("Blank page"), static_cast<int>(BrowserSettings::PageMode::Blank));
    m_newTabMode->addItem(QStringLiteral("Custom web address"), static_cast<int>(BrowserSettings::PageMode::Custom));
    m_newTabCustom = new QLineEdit(tabCard);
    m_newTabCustom->setPlaceholderText(QStringLiteral("https://example.com"));
    tabForm->addRow(QStringLiteral("New tab opens:"), m_newTabMode);
    tabForm->addRow(QStringLiteral("Custom URL:"), m_newTabCustom);
    qobject_cast<QVBoxLayout *>(tabCard->layout())->addLayout(tabForm);
    lay->addWidget(tabCard);

    lay->addStretch();

    connect(m_homeMode, &QComboBox::currentIndexChanged, this, &SettingsPage::saveAndNotify);
    connect(m_homeCustom, &QLineEdit::editingFinished, this, &SettingsPage::saveAndNotify);
    connect(m_newTabMode, &QComboBox::currentIndexChanged, this, &SettingsPage::saveAndNotify);
    connect(m_newTabCustom, &QLineEdit::editingFinished, this, &SettingsPage::saveAndNotify);
    return w;
}

QWidget *SettingsPage::buildSearchSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("Search engine"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *card = makeCard(w, QStringLiteral("Default address bar search"),
                          QStringLiteral("Typing a search query in the address bar uses this engine."));
    auto *form = new QFormLayout();
    form->setSpacing(12);

    m_searchEngine = new QComboBox(card);
    for (const auto &preset : BrowserSettings::searchEnginePresets()) {
        m_searchEngine->addItem(preset.name, preset.id);
    }
    m_searchCustom = new QLineEdit(card);
    m_searchCustom->setPlaceholderText(QStringLiteral("https://example.com/search?q=%s"));
    m_searchPreview = new QLabel(card);
    m_searchPreview->setObjectName(QStringLiteral("CardSubtitle"));
    m_searchPreview->setWordWrap(true);

    form->addRow(QStringLiteral("Search engine:"), m_searchEngine);
    form->addRow(QStringLiteral("Custom URL (%s):"), m_searchCustom);
    form->addRow(QStringLiteral("Preview:"), m_searchPreview);
    qobject_cast<QVBoxLayout *>(card->layout())->addLayout(form);
    lay->addWidget(card);
    lay->addStretch();

    connect(m_searchEngine, &QComboBox::currentIndexChanged, this, &SettingsPage::saveAndNotify);
    connect(m_searchCustom, &QLineEdit::editingFinished, this, &SettingsPage::saveAndNotify);
    return w;
}

QWidget *SettingsPage::buildEngineSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("Engine and JavaScript"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *jsCard = makeCard(w, QStringLiteral("JavaScript runtime"),
                            QStringLiteral("Hooda runs modern ES2023+ JavaScript through QuickJS-ng, with a legacy KJS fallback."));
    auto *form = new QFormLayout();
    form->setSpacing(12);

    m_jsEngineCombo = new QComboBox(jsCard);
    m_jsEngineCombo->addItem(QStringLiteral("NexusJS (QuickJS-ng ES2023+ — recommended)"), static_cast<int>(BrowserSettings::JsEngine::NexusJS));
    m_jsEngineCombo->addItem(QStringLiteral("Legacy KJS (ES5 compatibility mode)"), static_cast<int>(BrowserSettings::JsEngine::LegacyKJS));
    form->addRow(QStringLiteral("JavaScript engine:"), m_jsEngineCombo);

    m_jsEnabledCheck = new QCheckBox(QStringLiteral("Enable JavaScript on web pages"), jsCard);
    m_autoImagesCheck = new QCheckBox(QStringLiteral("Load images automatically"), jsCard);
    form->addRow(QString(), m_jsEnabledCheck);
    form->addRow(QString(), m_autoImagesCheck);
    qobject_cast<QVBoxLayout *>(jsCard->layout())->addLayout(form);
    lay->addWidget(jsCard);

    auto *gpuCard = makeCard(
        w, QStringLiteral("Hardware GPU acceleration"),
        QStringLiteral("Accelerates page painting and scrolling on AMD, Intel, NVIDIA, and Apple GPUs. Falls back automatically if a hardware GPU isn't available."));
    auto *gpuLay = qobject_cast<QVBoxLayout *>(gpuCard->layout());
    m_hwAccelCheck = new QCheckBox(QStringLiteral("Use GPU hardware acceleration when available (restarts on next launch)"), gpuCard);
    gpuLay->addWidget(m_hwAccelCheck);
    const auto &gpu = Hooda::GpuAccel::currentInfo();
    m_gpuStatusLabel = new QLabel(
        QStringLiteral("Graphics status: %1").arg(gpu.statusSummary.isEmpty() ? QStringLiteral("CPU rasterizer") : gpu.statusSummary),
        gpuCard);
    m_gpuStatusLabel->setObjectName(QStringLiteral("CardSubtitle"));
    m_gpuStatusLabel->setWordWrap(true);
    gpuLay->addWidget(m_gpuStatusLabel);
    lay->addWidget(gpuCard);

    lay->addStretch();

    connect(m_jsEngineCombo, &QComboBox::currentIndexChanged, this, &SettingsPage::saveAndNotify);
    connect(m_jsEnabledCheck, &QCheckBox::toggled, this, &SettingsPage::saveAndNotify);
    connect(m_autoImagesCheck, &QCheckBox::toggled, this, &SettingsPage::saveAndNotify);
    connect(m_hwAccelCheck, &QCheckBox::toggled, this, &SettingsPage::saveAndNotify);
    return w;
}

QWidget *SettingsPage::buildPrivacySection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("Privacy and data"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *card = makeCard(w, QStringLiteral("Clear browsing data"),
                          QStringLiteral("Remove stored cookies and site storage saved by websites. This can't be undone."));
    auto *btnRow = new QHBoxLayout();
    auto *clearCookiesBtn = new QPushButton(QStringLiteral("Clear cookies"), card);
    clearCookiesBtn->setObjectName(QStringLiteral("DangerButton"));
    auto *clearStorageBtn = new QPushButton(QStringLiteral("Clear site storage"), card);
    clearStorageBtn->setObjectName(QStringLiteral("SecondaryButton"));
    btnRow->addWidget(clearCookiesBtn);
    btnRow->addWidget(clearStorageBtn);
    btnRow->addStretch();
    qobject_cast<QVBoxLayout *>(card->layout())->addLayout(btnRow);

    m_privacyStatus = new QLabel(QString(), card);
    m_privacyStatus->setObjectName(QStringLiteral("CardSubtitle"));
    qobject_cast<QVBoxLayout *>(card->layout())->addWidget(m_privacyStatus);
    lay->addWidget(card);
    lay->addStretch();

    connect(clearCookiesBtn, &QPushButton::clicked, this, [this]() {
        BrowserSettings::instance().clearCookies();
        m_privacyStatus->setText(QStringLiteral("Cookies cleared."));
    });
    connect(clearStorageBtn, &QPushButton::clicked, this, [this]() {
        BrowserSettings::instance().clearLocalStorage();
        m_privacyStatus->setText(QStringLiteral("Site storage cleared."));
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

    auto *card = makeCard(w, QStringLiteral("Saved bookmarks"),
                          QStringLiteral("Select the star in the address bar on any site to save it here."));
    m_bookmarksList = new QListWidget(card);
    m_bookmarksList->setMinimumHeight(240);
    qobject_cast<QVBoxLayout *>(card->layout())->addWidget(m_bookmarksList);

    auto *btnRow = new QHBoxLayout();
    auto *openBtn = new QPushButton(QStringLiteral("Open selected"), card);
    auto *delBtn = new QPushButton(QStringLiteral("Remove selected"), card);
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

    // 1. Firefox Add-ons & Chrome Web Store installer card
    auto *storeCard = makeCard(
        w, QStringLiteral("Install from Firefox Add-ons or Chrome Web Store"),
        QStringLiteral("Search Firefox Add-ons directly, or paste an HTTPS Firefox Add-ons or Chrome Web Store URL. You'll review requested permissions before anything installs."));

    auto *searchRow = new QHBoxLayout();
    m_storeSearchInput = new QLineEdit(storeCard);
    m_storeSearchInput->setPlaceholderText(QStringLiteral("Search Firefox Add-ons (e.g. uBlock Origin, Dark Reader)..."));
    auto *searchBtn = new QPushButton(QStringLiteral("Search store"), storeCard);
    searchRow->addWidget(m_storeSearchInput, 1);
    searchRow->addWidget(searchBtn);
    qobject_cast<QVBoxLayout *>(storeCard->layout())->addLayout(searchRow);

    m_storeResultsList = new QListWidget(storeCard);
    m_storeResultsList->setMinimumHeight(140);
    m_storeResultsList->setMaximumHeight(200);
    m_storeResultsList->setVisible(false);
    qobject_cast<QVBoxLayout *>(storeCard->layout())->addWidget(m_storeResultsList);

    auto *storeInstallRow = new QHBoxLayout();
    auto *installSelectedStoreBtn = new QPushButton(QStringLiteral("Install selected from store"), storeCard);
    installSelectedStoreBtn->setVisible(false);
    auto *openAmoBtn = new QPushButton(QStringLiteral("Browse Firefox Add-ons"), storeCard);
    openAmoBtn->setObjectName(QStringLiteral("SecondaryButton"));
    auto *openCwsBtn = new QPushButton(QStringLiteral("Browse Chrome Web Store"), storeCard);
    openCwsBtn->setObjectName(QStringLiteral("SecondaryButton"));
    storeInstallRow->addWidget(installSelectedStoreBtn);
    storeInstallRow->addWidget(openAmoBtn);
    storeInstallRow->addWidget(openCwsBtn);
    storeInstallRow->addStretch();
    qobject_cast<QVBoxLayout *>(storeCard->layout())->addLayout(storeInstallRow);

    auto *urlRow = new QHBoxLayout();
    m_extUrlInput = new QLineEdit(storeCard);
    m_extUrlInput->setPlaceholderText(QStringLiteral("Paste HTTPS Firefox Add-ons or Chrome Web Store URL (or 32-char Chrome ID)..."));
    auto *installUrlBtn = new QPushButton(QStringLiteral("Install from URL"), storeCard);
    urlRow->addWidget(m_extUrlInput, 1);
    urlRow->addWidget(installUrlBtn);
    qobject_cast<QVBoxLayout *>(storeCard->layout())->addLayout(urlRow);

    auto *localRow = new QHBoxLayout();
    auto *loadUnpackedBtn = new QPushButton(QStringLiteral("Load unpacked folder..."), storeCard);
    loadUnpackedBtn->setObjectName(QStringLiteral("SecondaryButton"));
    auto *installPkgBtn = new QPushButton(QStringLiteral("Install local file (.zip, .xpi, .crx)..."), storeCard);
    installPkgBtn->setObjectName(QStringLiteral("SecondaryButton"));
    localRow->addWidget(loadUnpackedBtn);
    localRow->addWidget(installPkgBtn);
    localRow->addStretch();
    qobject_cast<QVBoxLayout *>(storeCard->layout())->addLayout(localRow);

    m_extensionsStatus = new QLabel(QString(), storeCard);
    m_extensionsStatus->setObjectName(QStringLiteral("CardSubtitle"));
    m_extensionsStatus->setWordWrap(true);
    qobject_cast<QVBoxLayout *>(storeCard->layout())->addWidget(m_extensionsStatus);
    lay->addWidget(storeCard);

    // 2. Installed extensions list
    auto *listCard = makeCard(w, QStringLiteral("Installed extensions"),
                              QStringLiteral("Select an extension to turn it on or off, or remove it."));
    m_extensionsList = new QListWidget(listCard);
    m_extensionsList->setMinimumHeight(210);
    qobject_cast<QVBoxLayout *>(listCard->layout())->addWidget(m_extensionsList);

    auto *actionRow = new QHBoxLayout();
    auto *toggleBtn = new QPushButton(QStringLiteral("Enable or disable"), listCard);
    auto *removeBtn = new QPushButton(QStringLiteral("Remove extension"), listCard);
    removeBtn->setObjectName(QStringLiteral("DangerButton"));
    actionRow->addWidget(toggleBtn);
    actionRow->addWidget(removeBtn);
    actionRow->addStretch();
    qobject_cast<QVBoxLayout *>(listCard->layout())->addLayout(actionRow);
    lay->addWidget(listCard);
    lay->addStretch();

    auto runStoreSearch = [this]() {
        const QString q = m_storeSearchInput->text().trimmed();
        if (q.isEmpty()) return;
        m_extensionsStatus->setText(QStringLiteral("Searching Firefox Add-ons for \"%1\"...").arg(q));
        Hooda::ExtensionManager::instance().searchFirefoxStore(q);
    };
    connect(searchBtn, &QPushButton::clicked, this, runStoreSearch);
    connect(m_storeSearchInput, &QLineEdit::returnPressed, this, runStoreSearch);

    connect(&Hooda::ExtensionManager::instance(), &Hooda::ExtensionManager::storeSearchFinished,
            this, [this, installSelectedStoreBtn](const QVector<Hooda::StoreExtensionItem> &results, const QString &err) {
        if (!m_storeResultsList) return;
        m_storeResultsList->clear();
        if (!err.isEmpty()) {
            m_extensionsStatus->setText(err);
            m_storeResultsList->setVisible(false);
            installSelectedStoreBtn->setVisible(false);
            return;
        }
        for (const auto &it : results) {
            const QString line = QStringLiteral("%1  v%2  ·  %3 users  —  %4")
                .arg(it.name, it.version, QString::number(it.users), it.summary.left(90));
            auto *row = new QListWidgetItem(line);
            row->setData(Qt::UserRole, it.downloadUrl);
            row->setData(Qt::UserRole + 1, it.name);
            m_storeResultsList->addItem(row);
        }
        m_storeResultsList->setVisible(!results.isEmpty());
        installSelectedStoreBtn->setVisible(!results.isEmpty());
        m_extensionsStatus->setText(QStringLiteral("Found %1 extension(s) on Firefox Add-ons. Select one and choose Install.").arg(results.size()));
    });

    auto installSelectedFromStore = [this]() {
        if (auto *it = m_storeResultsList->currentItem()) {
            const QString dlUrl = it->data(Qt::UserRole).toString();
            const QString name = it->data(Qt::UserRole + 1).toString();
            m_extensionsStatus->setText(QStringLiteral("Downloading and installing %1...").arg(name));
            Hooda::ExtensionManager::instance().installFromUrl(QUrl(dlUrl));
        }
    };
    connect(installSelectedStoreBtn, &QPushButton::clicked, this, installSelectedFromStore);
    connect(m_storeResultsList, &QListWidget::itemDoubleClicked, this, [installSelectedFromStore](QListWidgetItem *) {
        installSelectedFromStore();
    });

    connect(openAmoBtn, &QPushButton::clicked, this, [this]() {
        Q_EMIT openUrlRequested(QStringLiteral("https://addons.mozilla.org/en-US/firefox/extensions/"));
    });
    connect(openCwsBtn, &QPushButton::clicked, this, [this]() {
        Q_EMIT openUrlRequested(QStringLiteral("https://chromewebstore.google.com/"));
    });

    auto runUrlInstall = [this]() {
        const QString u = m_extUrlInput->text().trimmed();
        if (u.isEmpty()) return;
        m_extensionsStatus->setText(QStringLiteral("Downloading and installing extension..."));
        Hooda::ExtensionManager::instance().installFromUrl(QUrl::fromUserInput(u));
    };
    connect(installUrlBtn, &QPushButton::clicked, this, runUrlInstall);
    connect(m_extUrlInput, &QLineEdit::returnPressed, this, runUrlInstall);

    connect(&Hooda::ExtensionManager::instance(), &Hooda::ExtensionManager::installFromUrlFinished,
            this, [this](bool ok, const QString &, const QString &msg) {
        if (m_extensionsStatus) {
            m_extensionsStatus->setText(msg);
        }
        if (ok && m_extUrlInput) {
            m_extUrlInput->clear();
        }
    });

    connect(loadUnpackedBtn, &QPushButton::clicked, this, [this]() {
        const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Select unpacked extension folder"));
        if (dir.isEmpty()) return;
        QString err;
        const QString id = Hooda::ExtensionManager::instance().installFromFolder(dir, false, &err);
        if (id.isEmpty()) {
            m_extensionsStatus->setText(QStringLiteral("Could not load extension: %1").arg(err));
        } else {
            m_extensionsStatus->setText(QStringLiteral("Loaded extension %1.").arg(id));
        }
    });

    connect(installPkgBtn, &QPushButton::clicked, this, [this]() {
        const QString pkg = QFileDialog::getOpenFileName(
            this, QStringLiteral("Install extension package"), QString(),
            QStringLiteral("WebExtensions (*.zip *.xpi *.crx);;All files (*)"));
        if (pkg.isEmpty()) return;
        Hooda::ExtensionInfo preview;
        QString err;
        if (!Hooda::ExtensionManager::instance().inspectPackage(pkg, preview, &err)) {
            m_extensionsStatus->setText(QStringLiteral("Could not inspect package: %1").arg(err));
            return;
        }
        const QString summary = Hooda::ExtensionManager::formatPermissionSummary(preview, QStringLiteral("Local file"));
        const auto ans = QMessageBox::question(
            this, QStringLiteral("Install extension"),
            summary + QStringLiteral("\n\nInstall this extension in Hooda?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ans != QMessageBox::Yes) {
            m_extensionsStatus->setText(QStringLiteral("Extension install cancelled."));
            return;
        }
        const QString id = Hooda::ExtensionManager::instance().installFromPackage(pkg, &err);
        if (id.isEmpty()) {
            m_extensionsStatus->setText(QStringLiteral("Could not install extension: %1").arg(err));
        } else {
            m_extensionsStatus->setText(QStringLiteral("Installed extension %1.").arg(id));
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
            m_extensionsStatus->setText(QStringLiteral("Removed extension %1.").arg(id));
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
        const QString state = ext.enabled ? QStringLiteral("On") : QStringLiteral("Off");
        const QString perms = ext.permissions.isEmpty()
            ? QStringLiteral("none")
            : ext.permissions.join(QStringLiteral(", "));
        const QString label = QStringLiteral("[%1] %2  v%3  (MV%4)  ·  Scripts: %5  ·  Block rules: %6  ·  Permissions: %7")
            .arg(state, ext.name, ext.version, QString::number(ext.manifestVersion),
                 QString::number(ext.contentScripts.size()),
                 QString::number(ext.blockRules.size()), perms);
        auto *item = new QListWidgetItem(label);
        item->setData(Qt::UserRole, ext.id);
        m_extensionsList->addItem(item);
    }
    if (m_extensionsStatus && m_extensionsStatus->text().isEmpty()) {
        m_extensionsStatus->setText(QStringLiteral("Hooda has %1 extension(s) installed and blocked %2 request(s) in this session.")
            .arg(exts.size())
            .arg(Hooda::ExtensionManager::instance().totalBlockedCount()));
    }
}

QWidget *SettingsPage::buildDeveloperSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("Developer"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *toolsCard = makeCard(
        w, QStringLiteral("Developer tools"),
        QStringLiteral("Open the JavaScript console REPL and page source inspector at the bottom of the browser window (Ctrl+Alt+I)."));
    auto *openDtBtn = new QPushButton(QStringLiteral("Toggle developer tools drawer"), toolsCard);
    qobject_cast<QVBoxLayout *>(toolsCard->layout())->addWidget(openDtBtn, 0, Qt::AlignLeft);
    connect(openDtBtn, &QPushButton::clicked, this, [this]() {
        Q_EMIT toggleDevToolsRequested();
    });
    lay->addWidget(toolsCard);

    auto *diagCard = makeCard(
        w, QStringLiteral("Diagnostics and logging"),
        QStringLiteral("Enable verbose runtime logging for debugging websites and extensions."));
    auto *jsLogCheck = new QCheckBox(QStringLiteral("Log JavaScript console output to terminal (NEONEXUS_DEBUG_JS)"), diagCard);
    jsLogCheck->setChecked(qEnvironmentVariableIsSet("NEONEXUS_DEBUG_JS"));
    connect(jsLogCheck, &QCheckBox::toggled, this, [](bool on) {
        if (on) qputenv("NEONEXUS_DEBUG_JS", "1");
        else qunsetenv("NEONEXUS_DEBUG_JS");
    });
    auto *netLogCheck = new QCheckBox(QStringLiteral("Log HTTP network status codes to terminal (NEONEXUS_DEBUG_NET)"), diagCard);
    netLogCheck->setChecked(qEnvironmentVariableIsSet("NEONEXUS_DEBUG_NET"));
    connect(netLogCheck, &QCheckBox::toggled, this, [](bool on) {
        if (on) qputenv("NEONEXUS_DEBUG_NET", "1");
        else qunsetenv("NEONEXUS_DEBUG_NET");
    });
    qobject_cast<QVBoxLayout *>(diagCard->layout())->addWidget(jsLogCheck);
    qobject_cast<QVBoxLayout *>(diagCard->layout())->addWidget(netLogCheck);

    auto *infoLbl = new QLabel(
        QStringLiteral("Engine: KHTML (C++17) · UI: Qt %1 · JS: QuickJS-ng (ES6–ES2024) · Extensions: MV2/MV3")
            .arg(QString::fromLatin1(qVersion())), diagCard);
    infoLbl->setObjectName(QStringLiteral("CardSubtitle"));
    infoLbl->setWordWrap(true);
    qobject_cast<QVBoxLayout *>(diagCard->layout())->addWidget(infoLbl);
    lay->addWidget(diagCard);

    lay->addStretch();
    return w;
}

// About Hooda — Brand Guidelines Pages 2, 10, & 16:
// The portrait lives here (not in chrome), grounded on Lilac (#B9A7E8) with teal bandana,
// rising cleanly from the bottom edge (>= 180 px tall), telling Shannon's story once.
QWidget *SettingsPage::buildAboutSection() {
    auto *w = new QWidget();
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(32, 28, 32, 28);
    lay->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("About Hooda"), w);
    title->setObjectName(QStringLiteral("SectionHeading"));
    lay->addWidget(title);

    auto *heroCard = new QFrame(w);
    heroCard->setObjectName(QStringLiteral("AboutHeroCard"));
    auto *heroLay = new QHBoxLayout(heroCard);
    heroLay->setContentsMargins(28, 22, 24, 0); // bottom margin 0 so Shannon rises from the bottom edge
    heroLay->setSpacing(24);

    auto *storyCol = new QVBoxLayout();
    storyCol->setContentsMargins(0, 6, 0, 24);
    storyCol->setSpacing(10);

    auto *wordmark = new QLabel(heroCard);
    QPixmap wm(QStringLiteral(":/hooda/brand/wordmark-on-colour.png"));
    if (!wm.isNull()) {
        wordmark->setPixmap(wm.scaledToHeight(34, Qt::SmoothTransformation));
    }
    storyCol->addWidget(wordmark);

    auto *headline = new QLabel(QStringLiteral("Named after a dog, built around her"), heroCard);
    headline->setStyleSheet(QStringLiteral("font-size: 20px; font-weight: 600; color: #1B1513;"));
    headline->setWordWrap(true);
    storyCol->addWidget(headline);

    auto *story = new QLabel(
        QStringLiteral("Hooda is a web browser named after Shannon, a dog better known at home as Hooda. "
                       "Her silhouette is the icon, and her markings set the colours."),
        heroCard);
    story->setStyleSheet(QStringLiteral("font-size: 14px; color: #1B1513;"));
    story->setWordWrap(true);
    storyCol->addWidget(story);
    storyCol->addStretch();

    auto *portrait = new QLabel(heroCard);
    QPixmap pm(QStringLiteral(":/hooda/brand/portrait-teal-bandana.png"));
    if (!pm.isNull()) {
        portrait->setPixmap(pm.scaledToHeight(200, Qt::SmoothTransformation));
    }
    portrait->setAlignment(Qt::AlignBottom | Qt::AlignRight);

    heroLay->addLayout(storyCol, 1);
    heroLay->addWidget(portrait, 0, Qt::AlignBottom);
    lay->addWidget(heroCard);

    // GitHub Auto-Updater Card (Firefox / Chrome-style check -> download -> restart to update)
    auto *updateCard = makeCard(
        w, QStringLiteral("Hooda updates"),
        QStringLiteral("Check GitHub Releases for new Hooda versions, download the installer, and restart to update."));
    m_updateStatusLabel = new QLabel(QStringLiteral("Installed version: %1").arg(QApplication::applicationVersion()), updateCard);
    m_updateStatusLabel->setWordWrap(true);
    qobject_cast<QVBoxLayout *>(updateCard->layout())->addWidget(m_updateStatusLabel);

    m_updateProgress = new QProgressBar(updateCard);
    m_updateProgress->setRange(0, 100);
    m_updateProgress->setVisible(false);
    qobject_cast<QVBoxLayout *>(updateCard->layout())->addWidget(m_updateProgress);

    auto *updRow = new QHBoxLayout();
    m_checkUpdateBtn = new QPushButton(QStringLiteral("Check for updates"), updateCard);
    m_installUpdateBtn = new QPushButton(QStringLiteral("Download update"), updateCard);
    m_installUpdateBtn->setVisible(false);
    auto *ghBtn = new QPushButton(QStringLiteral("Open releases on GitHub"), updateCard);
    ghBtn->setObjectName(QStringLiteral("SecondaryButton"));
    updRow->addWidget(m_checkUpdateBtn);
    updRow->addWidget(m_installUpdateBtn);
    updRow->addWidget(ghBtn);
    updRow->addStretch();
    qobject_cast<QVBoxLayout *>(updateCard->layout())->addLayout(updRow);
    lay->addWidget(updateCard);

    connect(m_checkUpdateBtn, &QPushButton::clicked, this, &SettingsPage::checkForGitHubUpdate);
    connect(m_installUpdateBtn, &QPushButton::clicked, this, [this]() {
        if (!m_downloadedInstallerPath.isEmpty()) {
            launchDownloadedUpdate();
        } else {
            downloadGitHubUpdate();
        }
    });
    connect(ghBtn, &QPushButton::clicked, this, [this]() {
        Q_EMIT openUrlRequested(QStringLiteral("https://github.com/ShalalaX/hooda-browser/releases"));
    });

    auto *techCard = makeCard(
        w, QStringLiteral("Version 0.3.0"),
        QStringLiteral("Independent open-source C++17 browser continuing KHTML on Qt 6 with QuickJS-ng.\n"
                       "Includes native CSS Grid, Flexbox, custom properties, visual rendering, and Chrome/Firefox WebExtensions support."));
    lay->addWidget(techCard);
    lay->addStretch();
    return w;
}

void SettingsPage::checkForGitHubUpdate() {
    if (!m_updateStatusLabel) return;
    m_updateStatusLabel->setText(QStringLiteral("Checking GitHub for updates..."));
    m_checkUpdateBtn->setEnabled(false);
    m_installUpdateBtn->setVisible(false);
    m_downloadedInstallerPath.clear();

    QNetworkRequest req(QUrl(QStringLiteral("https://api.github.com/repos/ShalalaX/hooda-browser/releases/latest")));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Hooda/0.3"));
    req.setRawHeader("Accept", "application/vnd.github+json");

    QNetworkReply *reply = KIO::TransferJob::networkManager()->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_checkUpdateBtn->setEnabled(true);
        if (reply->error() != QNetworkReply::NoError) {
            m_updateStatusLabel->setText(QStringLiteral("Could not check for updates: %1").arg(reply->errorString()));
            return;
        }
        const QJsonObject rel = QJsonDocument::fromJson(reply->readAll()).object();
        const QString tag = rel.value(QStringLiteral("tag_name")).toString().trimmed();
        if (tag.isEmpty()) {
            m_updateStatusLabel->setText(QStringLiteral("No published releases found on GitHub."));
            return;
        }
        m_latestTag = tag;
        m_latestDownloadUrl.clear();

        const QJsonArray assets = rel.value(QStringLiteral("assets")).toArray();
        for (const QJsonValue &av : assets) {
            const QJsonObject ao = av.toObject();
            const QString name = ao.value(QStringLiteral("name")).toString().toLower();
            const QString dl = ao.value(QStringLiteral("browser_download_url")).toString();
#if defined(Q_OS_WIN)
            if (name.endsWith(QLatin1String(".exe"))) {
                m_latestDownloadUrl = dl;
                break;
            }
#elif defined(Q_OS_MAC)
            if (name.endsWith(QLatin1String(".dmg"))) {
                m_latestDownloadUrl = dl;
                break;
            }
#endif
        }

        QString cleanLatest = tag;
        if (cleanLatest.startsWith(QLatin1Char('v'), Qt::CaseInsensitive)) cleanLatest.remove(0, 1);
        const QVersionNumber curVer = QVersionNumber::fromString(QApplication::applicationVersion());
        const QVersionNumber latVer = QVersionNumber::fromString(cleanLatest);

        if (latVer > curVer) {
            m_updateStatusLabel->setText(QStringLiteral("Update available: Hooda %1 (installed: %2).")
                                             .arg(tag, QApplication::applicationVersion()));
            if (!m_latestDownloadUrl.isEmpty()) {
                m_installUpdateBtn->setText(QStringLiteral("Download %1").arg(tag));
                m_installUpdateBtn->setVisible(true);
            }
        } else {
            m_updateStatusLabel->setText(QStringLiteral("Hooda is up to date (version %1, latest on GitHub: %2).")
                                             .arg(QApplication::applicationVersion(), tag));
            if (!m_latestDownloadUrl.isEmpty()) {
                m_installUpdateBtn->setText(QStringLiteral("Reinstall %1").arg(tag));
                m_installUpdateBtn->setVisible(true);
            }
        }
    });
}

void SettingsPage::downloadGitHubUpdate() {
    if (m_latestDownloadUrl.isEmpty()) return;
    m_installUpdateBtn->setEnabled(false);
    m_checkUpdateBtn->setEnabled(false);
    m_updateProgress->setValue(0);
    m_updateProgress->setVisible(true);
    m_updateStatusLabel->setText(QStringLiteral("Downloading Hooda %1...").arg(m_latestTag));

    QNetworkRequest req{QUrl(m_latestDownloadUrl)};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Hooda/0.3"));

    QNetworkReply *reply = KIO::TransferJob::networkManager()->get(req);
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 rec, qint64 tot) {
        if (tot > 0 && m_updateProgress) {
            m_updateProgress->setValue(static_cast<int>((rec * 100) / tot));
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_checkUpdateBtn->setEnabled(true);
        m_installUpdateBtn->setEnabled(true);
        if (reply->error() != QNetworkReply::NoError) {
            m_updateProgress->setVisible(false);
            m_updateStatusLabel->setText(QStringLiteral("Download failed: %1").arg(reply->errorString()));
            return;
        }
        const QString tmpDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + QStringLiteral("/HoodaUpdate");
        QDir().mkpath(tmpDir);
        const QString fname = QUrl(m_latestDownloadUrl).fileName().isEmpty()
            ? QStringLiteral("Hooda-update.exe")
            : QUrl(m_latestDownloadUrl).fileName();
        const QString outPath = tmpDir + QLatin1Char('/') + fname;
        QFile f(outPath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            m_updateStatusLabel->setText(QStringLiteral("Could not save installer to %1.").arg(outPath));
            return;
        }
        f.write(reply->readAll());
        f.close();

        m_downloadedInstallerPath = outPath;
        m_updateProgress->setValue(100);
        m_updateStatusLabel->setText(QStringLiteral("Update ready. Restart when it suits you."));
        m_installUpdateBtn->setText(QStringLiteral("Restart to update"));
    });
}

void SettingsPage::launchDownloadedUpdate() {
    if (m_downloadedInstallerPath.isEmpty() || !QFile::exists(m_downloadedInstallerPath)) return;
#if defined(Q_OS_WIN)
    if (QProcess::startDetached(m_downloadedInstallerPath, {})) {
        QApplication::quit();
    } else {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_downloadedInstallerPath));
        QApplication::quit();
    }
#else
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_downloadedInstallerPath));
#endif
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

    const int themeTarget = static_cast<int>(cfg.themeMode());
    for (int i = 0; i < m_themeCombo->count(); ++i) {
        if (m_themeCombo->itemData(i).toInt() == themeTarget) {
            m_themeCombo->setCurrentIndex(i);
            break;
        }
    }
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
    if (m_hwAccelCheck) {
        m_hwAccelCheck->setChecked(cfg.hardwareAcceleration());
    }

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
    if (m_hwAccelCheck) {
        cfg.setHardwareAcceleration(m_hwAccelCheck->isChecked());
    }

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
