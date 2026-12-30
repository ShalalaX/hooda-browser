#ifndef NEONEXUS_COMPAT_KPARTS_BROWSEREXTENSION_H
#define NEONEXUS_COMPAT_KPARTS_BROWSEREXTENSION_H

#include "readonlypart.h"
#include "../kio/global.h"
#include "../kmisc.h"
#include <QAction>
#include <QDataStream>
#include <QList>
#include <QMap>
#include <QPoint>
#include <QRect>
#include <QStringList>
#include <QUrl>

class KFileItemList;

namespace KParts {

class BrowserInterface;

struct WindowArgs {
    WindowArgs() = default;
    WindowArgs(const QRect &r, bool fs, bool mb, bool tb, bool sb, bool res)
        : m_x(r.x()), m_y(r.y()), m_width(r.width()), m_height(r.height()),
          m_fullscreen(fs), m_menuBarVisible(mb), m_toolBarsVisible(tb),
          m_statusBarVisible(sb), m_resizable(res) {}
    void setX(int x) { m_x = x; }
    int x() const { return m_x; }
    void setY(int y) { m_y = y; }
    int y() const { return m_y; }
    void setWidth(int w) { m_width = w; }
    int width() const { return m_width; }
    void setHeight(int h) { m_height = h; }
    int height() const { return m_height; }
    void setFullScreen(bool fs) { m_fullscreen = fs; }
    bool isFullScreen() const { return m_fullscreen; }
    void setMenuBarVisible(bool v) { m_menuBarVisible = v; }
    bool isMenuBarVisible() const { return m_menuBarVisible; }
    void setToolBarsVisible(bool v) { m_toolBarsVisible = v; }
    bool toolBarsVisible() const { return m_toolBarsVisible; }
    void setStatusBarVisible(bool v) { m_statusBarVisible = v; }
    bool isStatusBarVisible() const { return m_statusBarVisible; }
    void setScrollBarsVisible(bool v) { m_scrollBarsVisible = v; }
    bool scrollBarsVisible() const { return m_scrollBarsVisible; }
    void setResizable(bool r) { m_resizable = r; }
    bool isResizable() const { return m_resizable; }
    void setLowerWindow(bool l) { m_lowerWindow = l; }
    bool lowerWindow() const { return m_lowerWindow; }

private:
    int m_x = -1, m_y = -1, m_width = -1, m_height = -1;
    bool m_fullscreen = false, m_menuBarVisible = true, m_toolBarsVisible = true;
    bool m_statusBarVisible = true, m_scrollBarsVisible = true, m_resizable = true, m_lowerWindow = false;
};

struct BrowserArguments {
    QStringList docState;
    QString frameName;
    bool trustedSource = false;
    QByteArray postData;
    QString contentType() const { return m_contentType; }
    void setContentType(const QString &ct) { m_contentType = ct; }
    bool doPost() const { return m_doPost; }
    void setDoPost(bool b) { m_doPost = b; }
    bool lockHistory() const { return m_lockHistory; }
    void setLockHistory(bool b) { m_lockHistory = b; }
    bool newTab() const { return m_newTab; }
    void setNewTab(bool b) { m_newTab = b; }
    bool forcesNewWindow() const { return m_forcesNewWindow; }
    void setForcesNewWindow(bool b) { m_forcesNewWindow = b; }
    bool redirectedRequest() const { return m_redirected; }
    void setRedirectedRequest(bool b) { m_redirected = b; }
    bool softReload = false;

private:
    QString m_contentType;
    bool m_doPost = false;
    bool m_lockHistory = false;
    bool m_newTab = false;
    bool m_forcesNewWindow = false;
    bool m_redirected = false;
};

class BrowserExtension : public QObject {
    Q_OBJECT
public:
    enum PopupFlag {
        DefaultPopupItems = 0x0000,
        ShowNavigationItems = 0x0001,
        ShowUp = 0x0002,
        ShowReload = 0x0004,
        ShowBookmark = 0x0008,
        ShowCreateDirectory = 0x0010,
        ShowTextSelectionItems = 0x0020,
        NoDeletion = 0x0040,
        IsLink = 0x0080,
        ShowUrlOperations = 0x0100,
        ShowProperties = 0x200
    };
    Q_DECLARE_FLAGS(PopupFlags, PopupFlag)

    using ActionGroupMap = QMap<QString, QList<QAction *>>;
    using ActionSlotMap = QMap<QByteArray, QByteArray>;

    explicit BrowserExtension(ReadOnlyPart *parent) : QObject(parent) {}
    ~BrowserExtension() override = default;

    static BrowserExtension *childObject(QObject *obj) {
        return obj ? obj->findChild<BrowserExtension *>(QString(), Qt::FindDirectChildrenOnly) : nullptr;
    }

    virtual void setBrowserArguments(const BrowserArguments &args) { m_browserArgs = args; }
    BrowserArguments browserArguments() const { return m_browserArgs; }
    virtual int xOffset() { return 0; }
    virtual int yOffset() { return 0; }
    virtual void saveState(QDataStream &) {}
    virtual void restoreState(QDataStream &) {}
    bool isURLDropHandlingEnabled() const { return m_urlDrop; }
    void setURLDropHandlingEnabled(bool enable) { m_urlDrop = enable; }
    void setBrowserInterface(BrowserInterface *impl) { m_iface = impl; }
    BrowserInterface *browserInterface() const { return m_iface; }
    bool isActionEnabled(const char *name) const { return m_enabledActions.value(QByteArray(name), false); }
    QString actionText(const char *name) const { return m_actionTexts.value(QByteArray(name)); }
    static ActionSlotMap actionSlotMap() { return {}; }
    static ActionSlotMap *actionSlotMapPtr() { static ActionSlotMap m; return &m; }

Q_SIGNALS:
    void enableAction(const char *name, bool enabled);
    void setActionText(const char *name, const QString &text);
    void openUrlRequest(const QUrl &url,
                        const KParts::OpenUrlArguments &args = KParts::OpenUrlArguments(),
                        const KParts::BrowserArguments &browserArgs = KParts::BrowserArguments());
    void openUrlRequestDelayed(const QUrl &url,
                               const KParts::OpenUrlArguments &args = KParts::OpenUrlArguments(),
                               const KParts::BrowserArguments &browserArgs = KParts::BrowserArguments());
    void openUrlNotify();
    void setLocationBarUrl(const QString &url);
    void setIconUrl(const QUrl &url);
    void createNewWindow(const QUrl &url,
                         const KParts::OpenUrlArguments &args = KParts::OpenUrlArguments(),
                         const KParts::BrowserArguments &browserArgs = KParts::BrowserArguments(),
                         const KParts::WindowArgs &windowArgs = KParts::WindowArgs(),
                         KParts::ReadOnlyPart **part = nullptr);
    void loadingProgress(int percent);
    void speedProgress(int bytesPerSecond);
    void infoMessage(const QString &);
    void popupMenu(const QPoint &global, const KFileItemList &items,
                   const KParts::OpenUrlArguments &args = KParts::OpenUrlArguments(),
                   const KParts::BrowserArguments &browserArgs = KParts::BrowserArguments(),
                   KParts::BrowserExtension::PopupFlags flags = DefaultPopupItems,
                   const KParts::BrowserExtension::ActionGroupMap &actionGroups = ActionGroupMap());
    void popupMenu(const QPoint &global, const QUrl &url, mode_t mode = static_cast<mode_t>(-1),
                   const KParts::OpenUrlArguments &args = KParts::OpenUrlArguments(),
                   const KParts::BrowserArguments &browserArgs = KParts::BrowserArguments(),
                   KParts::BrowserExtension::PopupFlags flags = DefaultPopupItems,
                   const KParts::BrowserExtension::ActionGroupMap &actionGroups = ActionGroupMap());
    void selectionInfo(const QString &text);
    void mouseOverInfo(const KFileItem &item);
    void addWebSideBar(const QUrl &url, const QString &name);
    void moveTopLevelWidget(int x, int y);
    void resizeTopLevelWidget(int w, int h);
    void requestFocus(KParts::ReadOnlyPart *part);
    void setPageSecurity(int);
    void itemsRemoved(const KFileItemList &items);
    void pasteRequest();

protected:
    BrowserArguments m_browserArgs;
    bool m_urlDrop = false;
    BrowserInterface *m_iface = nullptr;
    QMap<QByteArray, bool> m_enabledActions;
    QMap<QByteArray, QString> m_actionTexts;
};

Q_DECLARE_OPERATORS_FOR_FLAGS(BrowserExtension::PopupFlags)

} // namespace KParts

#endif
