#include "SettingsDialog.h"
#include "Settings.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

namespace NeoNexus {

SettingsDialog::SettingsDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("Neo Nexus Settings"));
    resize(520, 400);

    auto &cfg = BrowserSettings::instance();

    auto *mainLayout = new QVBoxLayout(this);
    auto *tabs = new QTabWidget(this);
    mainLayout->addWidget(tabs);

    // --- General Tab ---
    auto *generalPage = new QWidget(this);
    auto *generalLay = new QVBoxLayout(generalPage);

    auto *homeBox = new QGroupBox(QStringLiteral("Home Page & Startup"), generalPage);
    auto *homeForm = new QFormLayout(homeBox);
    m_homeMode = new QComboBox(homeBox);
    m_homeMode->addItem(QStringLiteral("Neo Nexus Welcome Page"), static_cast<int>(BrowserSettings::PageMode::Welcome));
    m_homeMode->addItem(QStringLiteral("Blank Page"), static_cast<int>(BrowserSettings::PageMode::Blank));
    m_homeMode->addItem(QStringLiteral("Custom URL"), static_cast<int>(BrowserSettings::PageMode::Custom));
    m_homeMode->setCurrentIndex(static_cast<int>(cfg.homePageMode()));
    m_homeCustom = new QLineEdit(cfg.homePageCustomUrl(), homeBox);
    m_homeCustom->setPlaceholderText(QStringLiteral("https://example.com"));
    homeForm->addRow(QStringLiteral("On Startup / Home:"), m_homeMode);
    homeForm->addRow(QStringLiteral("Custom Home URL:"), m_homeCustom);
    generalLay->addWidget(homeBox);

    auto *tabBox = new QGroupBox(QStringLiteral("New Tabs"), generalPage);
    auto *tabForm = new QFormLayout(tabBox);
    m_newTabMode = new QComboBox(tabBox);
    m_newTabMode->addItem(QStringLiteral("Neo Nexus Welcome Page"), static_cast<int>(BrowserSettings::PageMode::Welcome));
    m_newTabMode->addItem(QStringLiteral("Blank Page"), static_cast<int>(BrowserSettings::PageMode::Blank));
    m_newTabMode->addItem(QStringLiteral("Custom URL"), static_cast<int>(BrowserSettings::PageMode::Custom));
    m_newTabMode->setCurrentIndex(static_cast<int>(cfg.newTabMode()));
    m_newTabCustom = new QLineEdit(cfg.newTabCustomUrl(), tabBox);
    m_newTabCustom->setPlaceholderText(QStringLiteral("https://example.com"));
    tabForm->addRow(QStringLiteral("New Tab Opens:"), m_newTabMode);
    tabForm->addRow(QStringLiteral("Custom New Tab URL:"), m_newTabCustom);
    generalLay->addWidget(tabBox);
    generalLay->addStretch();
    tabs->addTab(generalPage, QStringLiteral("General"));

    // --- Search Tab ---
    auto *searchPage = new QWidget(this);
    auto *searchLay = new QVBoxLayout(searchPage);
    auto *searchBox = new QGroupBox(QStringLiteral("Address Bar Search"), searchPage);
    auto *searchForm = new QFormLayout(searchBox);

    m_searchEngine = new QComboBox(searchBox);
    const auto presets = BrowserSettings::searchEnginePresets();
    int selectedIdx = 0;
    for (int i = 0; i < presets.size(); ++i) {
        m_searchEngine->addItem(presets[i].name, presets[i].id);
        if (presets[i].id == cfg.searchEngineId()) selectedIdx = i;
    }
    m_searchEngine->setCurrentIndex(selectedIdx);

    m_searchCustom = new QLineEdit(cfg.customSearchTemplate(), searchBox);
    m_searchCustom->setPlaceholderText(QStringLiteral("https://example.com/search?q=%s"));

    searchForm->addRow(QStringLiteral("Default Search Engine:"), m_searchEngine);
    searchForm->addRow(QStringLiteral("Custom Search URL (%s):"), m_searchCustom);
    auto *hint = new QLabel(QStringLiteral("Typing keywords in the URL bar automatically searches using this engine.\nUse %s where the search query should be inserted."), searchBox);
    hint->setWordWrap(true);
    searchForm->addRow(hint);
    searchLay->addWidget(searchBox);
    searchLay->addStretch();
    tabs->addTab(searchPage, QStringLiteral("Search"));

    // --- Content & Privacy Tab ---
    auto *contentPage = new QWidget(this);
    auto *contentLay = new QVBoxLayout(contentPage);
    auto *engineBox = new QGroupBox(QStringLiteral("Web Engine"), contentPage);
    auto *engineForm = new QFormLayout(engineBox);

    m_jsEnabled = new QCheckBox(QStringLiteral("Enable JavaScript (KJS)"), engineBox);
    m_jsEnabled->setChecked(cfg.javascriptEnabled());
    m_autoLoadImages = new QCheckBox(QStringLiteral("Automatically load images"), engineBox);
    m_autoLoadImages->setChecked(cfg.autoLoadImages());
    m_defaultZoom = new QSpinBox(engineBox);
    m_defaultZoom->setRange(50, 200);
    m_defaultZoom->setSingleStep(10);
    m_defaultZoom->setSuffix(QStringLiteral("%"));
    m_defaultZoom->setValue(cfg.defaultZoomPercent());

    engineForm->addRow(m_jsEnabled);
    engineForm->addRow(m_autoLoadImages);
    engineForm->addRow(QStringLiteral("Default Page Zoom:"), m_defaultZoom);
    contentLay->addWidget(engineBox);

    auto *privBox = new QGroupBox(QStringLiteral("Privacy"), contentPage);
    auto *privLay = new QVBoxLayout(privBox);
    auto *clearCookiesBtn = new QPushButton(QStringLiteral("Clear All Cookies"), privBox);
    connect(clearCookiesBtn, &QPushButton::clicked, this, [this]() {
        BrowserSettings::instance().clearCookies();
        QMessageBox::information(this, QStringLiteral("Neo Nexus"), QStringLiteral("All session cookies have been cleared."));
    });
    privLay->addWidget(clearCookiesBtn, 0, Qt::AlignLeft);
    contentLay->addWidget(privBox);
    contentLay->addStretch();
    tabs->addTab(contentPage, QStringLiteral("Content && Privacy"));

    // Dialog buttons
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::onSave);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttons);

    connect(m_homeMode, &QComboBox::currentIndexChanged, this, &SettingsDialog::updateFieldStates);
    connect(m_newTabMode, &QComboBox::currentIndexChanged, this, &SettingsDialog::updateFieldStates);
    connect(m_searchEngine, &QComboBox::currentIndexChanged, this, &SettingsDialog::updateFieldStates);
    updateFieldStates();
}

void SettingsDialog::updateFieldStates() {
    m_homeCustom->setEnabled(m_homeMode->currentData().toInt() == static_cast<int>(BrowserSettings::PageMode::Custom));
    m_newTabCustom->setEnabled(m_newTabMode->currentData().toInt() == static_cast<int>(BrowserSettings::PageMode::Custom));
    m_searchCustom->setEnabled(m_searchEngine->currentData().toString() == QLatin1String("custom"));
}

void SettingsDialog::onSave() {
    auto &cfg = BrowserSettings::instance();
    cfg.setHomePageMode(static_cast<BrowserSettings::PageMode>(m_homeMode->currentData().toInt()));
    cfg.setHomePageCustomUrl(m_homeCustom->text().trimmed());
    cfg.setNewTabMode(static_cast<BrowserSettings::PageMode>(m_newTabMode->currentData().toInt()));
    cfg.setNewTabCustomUrl(m_newTabCustom->text().trimmed());
    cfg.setSearchEngineId(m_searchEngine->currentData().toString());
    cfg.setCustomSearchTemplate(m_searchCustom->text().trimmed());
    cfg.setJavascriptEnabled(m_jsEnabled->isChecked());
    cfg.setAutoLoadImages(m_autoLoadImages->isChecked());
    cfg.setDefaultZoomPercent(m_defaultZoom->value());
    cfg.save();
    accept();
}

} // namespace NeoNexus
