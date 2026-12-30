#ifndef NEONEXUS_COMPAT_KACTION_HELPERS_H
#define NEONEXUS_COMPAT_KACTION_HELPERS_H

#include <QAction>
#include <QActionGroup>
#include <QIcon>
#include <QMenu>
#include <QStringList>
#include <QToolButton>
#include <QWidgetAction>

class KToggleAction : public QAction {
    Q_OBJECT
public:
    explicit KToggleAction(QObject *parent = nullptr) : QAction(parent) { setCheckable(true); }
    KToggleAction(const QString &text, QObject *parent = nullptr) : QAction(text, parent) { setCheckable(true); }
    KToggleAction(const QIcon &icon, const QString &text, QObject *parent = nullptr) : QAction(icon, text, parent) { setCheckable(true); }
};

class KToggleFullScreenAction : public KToggleAction {
    Q_OBJECT
public:
    explicit KToggleFullScreenAction(QWidget * = nullptr, QObject *parent = nullptr) : KToggleAction(parent) {}
    void setFullScreen(QWidget *, bool) {}
};

class KActionMenu : public QAction {
    Q_OBJECT
public:
    explicit KActionMenu(QObject *parent = nullptr) : QAction(parent), m_menu(new QMenu()) { setMenu(m_menu); }
    KActionMenu(const QString &text, QObject *parent = nullptr) : QAction(text, parent), m_menu(new QMenu()) { setMenu(m_menu); }
    KActionMenu(const QIcon &icon, const QString &text, QObject *parent = nullptr) : QAction(icon, text, parent), m_menu(new QMenu()) { setMenu(m_menu); }
    ~KActionMenu() override { delete m_menu; }
    QMenu *menu() const { return m_menu; }
    void addAction(QAction *a) { m_menu->addAction(a); }
    void removeAction(QAction *a) { m_menu->removeAction(a); }
    void setDelayed(bool) {}
    void setStickyMenu(bool) {}
private:
    QMenu *m_menu;
};

class KSelectAction : public KActionMenu {
    Q_OBJECT
public:
    enum ToolBarMode { MenuMode = 0, ComboBoxMode = 1 };
    explicit KSelectAction(QObject *parent = nullptr) : KActionMenu(parent), m_group(new QActionGroup(this)) {}
    KSelectAction(const QString &text, QObject *parent = nullptr) : KActionMenu(text, parent), m_group(new QActionGroup(this)) {}
    KSelectAction(const QIcon &icon, const QString &text, QObject *parent = nullptr) : KActionMenu(icon, text, parent), m_group(new QActionGroup(this)) {}
    void setToolBarMode(ToolBarMode) {}
    void setToolButtonPopupMode(QToolButton::ToolButtonPopupMode) {}
    QActionGroup *selectableActionGroup() const { return m_group; }
    bool setCurrentAction(QAction *) { return true; }
    void setItems(const QStringList &items) { m_items = items; }
    QStringList items() const { return m_items; }
    void setCurrentItem(int idx) { m_current = idx; }
    bool setCurrentItem(const QString &item) {
        int idx = m_items.indexOf(item);
        if (idx >= 0) { m_current = idx; return true; }
        return false;
    }
    int currentItem() const { return m_current; }
    QString currentText() const { return m_items.value(m_current); }
    QAction *addAction(const QString &text) {
        m_items.append(text);
        auto *a = new QAction(text, this);
        m_group->addAction(a);
        KActionMenu::addAction(a);
        return a;
    }
    void addAction(QAction *a) { if (a) m_group->addAction(a); KActionMenu::addAction(a); }
    void clear() { m_items.clear(); m_current = -1; }
    void setComboWidth(int) {}
Q_SIGNALS:
    void triggered(int index);
    void triggered(const QString &text);
    void textTriggered(const QString &text);
private:
    QActionGroup *m_group = nullptr;
    QStringList m_items;
    int m_current = -1;
};

#endif
