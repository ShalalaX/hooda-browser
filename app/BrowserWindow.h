#ifndef NEONEXUS_BROWSER_WINDOW_H
#define NEONEXUS_BROWSER_WINDOW_H

#include <QMainWindow>
#include <QUrl>
#include <QVector>

class KHTMLPart;
class QAction;
class QDockWidget;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QStackedWidget;
class QTabBar;
class QTabWidget;
class QWidget;

namespace NeoNexus {

class SettingsPage;

class BrowserWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit BrowserWindow(const QUrl &initialUrl = QUrl(), bool privateMode = false, QWidget *parent = nullptr);
    ~BrowserWindow() override;

    KHTMLPart *createTab(const QUrl &url = QUrl());
    KHTMLPart *currentPart() const;
    void navigateTo(const QString &urlOrQuery);
    void openSettingsTab(int sectionIndex = -1);
    bool isPrivateMode() const { return m_privateMode; }

    static QIcon hoodaAppIcon(bool privateMode = false);

private Q_SLOTS:
    void onAddressEntered();
    void onTabChanged(int index);
    void onTabCloseRequested(int index);
    void onReload();
    void onStop();
    void onBack();
    void onForward();
    void onHome();
    void onToggleDevTools();
    void onOpenSettings();
    void onToggleBookmark();
    void onShowSslInfo();
    void onShowBrowserMenu();
    void onConsoleCommand();
    void applySettingsToTabs();
    void rebuildBookmarksBar();
    void rebuildExtensionsBar();

private:
    struct TabEntry {
        KHTMLPart *part = nullptr;        // nullptr for native UI tabs like about:settings
        SettingsPage *settingsPage = nullptr;
        QWidget *widget = nullptr;
        QVector<QUrl> history;
        int historyIndex = -1;
    };

    void setupUi();
    void setupMenus();
    void applyTheme();
    bool isDarkUiActive() const;
    void loadUrlInPart(KHTMLPart *part, const QUrl &url);
    void loadWelcomePage(KHTMLPart *part);
    void loadPrivatePage(KHTMLPart *part);
    void loadBlankPage(KHTMLPart *part);
    void updateNavigationState();
    void updateSourceInspector();
    void updateUrlPlaceholder();
    void updateSecurityAndBookmarkBadges(const QUrl &url);
    void updateToolbarIcons();
    void attachTabCloseButton(int tabIndex);
    void appendConsoleLine(const QString &level, const QString &text);
    void openExtensionPopup(const QString &extId, QWidget *anchor);

    bool m_privateMode = false;
    QNetworkAccessManager *m_privateNam = nullptr;
    quintptr m_registeredPrivateWinId = 0;
    QUrl m_currentDisplayUrl;

    QWidget *m_tabStrip = nullptr;
    QTabBar *m_tabBar = nullptr;
    QPushButton *m_newTabBtn = nullptr;
    QWidget *m_navBar = nullptr;
    QWidget *m_extensionsBar = nullptr;
    QWidget *m_bookmarksBar = nullptr;
    QStackedWidget *m_tabStack = nullptr;

    QPushButton *m_backBtn = nullptr;
    QPushButton *m_forwardBtn = nullptr;
    QPushButton *m_reloadBtn = nullptr;
    QPushButton *m_homeBtn = nullptr;
    QPushButton *m_securityBtn = nullptr;
    QLineEdit *m_urlBar = nullptr;
    QPushButton *m_bookmarkBtn = nullptr;
    QPushButton *m_menuBtn = nullptr;

    QProgressBar *m_progress = nullptr;
    QDockWidget *m_devToolsDock = nullptr;
    QTabWidget *m_devToolsTabs = nullptr;
    QPlainTextEdit *m_consoleOutput = nullptr;
    QLineEdit *m_consoleInput = nullptr;
    QPlainTextEdit *m_sourceView = nullptr;

    QVector<TabEntry> m_entries;
};

} // namespace NeoNexus

#endif // NEONEXUS_BROWSER_WINDOW_H
