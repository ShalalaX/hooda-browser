#ifndef NEONEXUS_SETTINGS_PAGE_H
#define NEONEXUS_SETTINGS_PAGE_H

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QSlider;
class QStackedWidget;

namespace NeoNexus {

// Modern Firefox / Chrome-style in-tab Settings page (about:settings)
class SettingsPage : public QWidget {
    Q_OBJECT
public:
    explicit SettingsPage(QWidget *parent = nullptr);
    void refreshBookmarksList();
    void refreshExtensionsList();
    void selectSection(int index);
    void setDarkTheme(bool dark);

Q_SIGNALS:
    void openUrlRequested(const QString &url);

private:
    QWidget *buildAppearanceSection();
    QWidget *buildHomeAndTabsSection();
    QWidget *buildSearchSection();
    QWidget *buildEngineSection();
    QWidget *buildPrivacySection();
    QWidget *buildBookmarksSection();
    QWidget *buildExtensionsSection();
    QWidget *buildAboutSection();

    void syncFromSettings();
    void saveAndNotify();
    void updateConditionalFields();

    bool m_loading = false;

    QLabel *m_brandWordmark = nullptr;
    QListWidget *m_sidebar = nullptr;
    QStackedWidget *m_stack = nullptr;
    QLabel *m_savedToast = nullptr;

    // Appearance
    QComboBox *m_themeCombo = nullptr;
    QCheckBox *m_showBookmarksCheck = nullptr;
    QSlider *m_zoomSlider = nullptr;
    QLabel *m_zoomValueLabel = nullptr;

    // Home & New Tabs
    QComboBox *m_homeMode = nullptr;
    QLineEdit *m_homeCustom = nullptr;
    QComboBox *m_newTabMode = nullptr;
    QLineEdit *m_newTabCustom = nullptr;

    // Search
    QComboBox *m_searchEngine = nullptr;
    QLineEdit *m_searchCustom = nullptr;
    QLabel *m_searchPreview = nullptr;

    // Engine
    QComboBox *m_jsEngineCombo = nullptr;
    QCheckBox *m_jsEnabledCheck = nullptr;
    QCheckBox *m_autoImagesCheck = nullptr;

    // Privacy
    QLabel *m_privacyStatus = nullptr;

    // Bookmarks
    QListWidget *m_bookmarksList = nullptr;

    // Extensions
    QLineEdit *m_storeSearchInput = nullptr;
    QListWidget *m_storeResultsList = nullptr;
    QLineEdit *m_extUrlInput = nullptr;
    QListWidget *m_extensionsList = nullptr;
    QLabel *m_extensionsStatus = nullptr;
};

} // namespace NeoNexus

#endif // NEONEXUS_SETTINGS_PAGE_H
