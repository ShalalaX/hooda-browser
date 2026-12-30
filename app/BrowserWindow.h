#ifndef NEONEXUS_BROWSERWINDOW_H
#define NEONEXUS_BROWSERWINDOW_H

#include <QMainWindow>
#include <QUrl>

class QLineEdit;
class QProgressBar;
class QTabWidget;
class QAction;
class QDockWidget;
class QPlainTextEdit;
class KHTMLPart;

namespace NeoNexus {

class BrowserWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit BrowserWindow(const QUrl &initialUrl = QUrl(), QWidget *parent = nullptr);
    ~BrowserWindow() override = default;

    KHTMLPart *createTab(const QUrl &url = QUrl());
    void navigateTo(const QString &input);
    void loadUrlInPart(KHTMLPart *part, const QUrl &url);
    void loadWelcomePage(KHTMLPart *part);
    void loadBlankPage(KHTMLPart *part);
    KHTMLPart *currentPart() const;

private Q_SLOTS:
    void onAddressEntered();
    void onTabChanged(int index);
    void onTabCloseRequested(int index);
    void onReload();
    void onStop();
    void onBack();
    void onForward();
    void onHome();
    void onToggleSource();
    void onOpenSettings();
    void applySettingsToTabs();

private:
    void setupUi();
    void setupMenus();
    void updateNavigationState();
    void updateSourceInspector();
    void updateUrlPlaceholder();

    struct TabEntry {
        KHTMLPart *part = nullptr;
        QList<QUrl> history;
        int historyIndex = -1;
    };

    QTabWidget *m_tabs = nullptr;
    QLineEdit *m_urlBar = nullptr;
    QProgressBar *m_progress = nullptr;
    QAction *m_backAct = nullptr;
    QAction *m_forwardAct = nullptr;
    QAction *m_reloadAct = nullptr;
    QAction *m_stopAct = nullptr;
    QDockWidget *m_sourceDock = nullptr;
    QPlainTextEdit *m_sourceView = nullptr;
    QList<TabEntry> m_entries;
};

} // namespace NeoNexus

#endif // NEONEXUS_BROWSERWINDOW_H
