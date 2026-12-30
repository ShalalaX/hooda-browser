#ifndef NEONEXUS_COMPAT_KSTANDARDGUIITEM_H
#define NEONEXUS_COMPAT_KSTANDARDGUIITEM_H

#include <QAbstractButton>
#include <QIcon>
#include <QString>

class KGuiItem {
public:
    KGuiItem(const QString &text = QString(), const QString &iconName = QString(),
             const QString &toolTip = QString(), const QString &whatsThis = QString())
        : m_text(text), m_iconName(iconName), m_toolTip(toolTip), m_whatsThis(whatsThis) {}
    QString text() const { return m_text; }
    QString iconName() const { return m_iconName; }
    static void assign(QAbstractButton *button, const KGuiItem &item) {
        if (button) button->setText(item.text());
    }
private:
    QString m_text, m_iconName, m_toolTip, m_whatsThis;
};

namespace KStandardGuiItem {
inline KGuiItem ok() { return KGuiItem(QStringLiteral("OK")); }
inline KGuiItem cancel() { return KGuiItem(QStringLiteral("Cancel")); }
inline KGuiItem cont() { return KGuiItem(QStringLiteral("Continue")); }
inline KGuiItem yes() { return KGuiItem(QStringLiteral("Yes")); }
inline KGuiItem no() { return KGuiItem(QStringLiteral("No")); }
inline KGuiItem save() { return KGuiItem(QStringLiteral("Save")); }
inline KGuiItem open() { return KGuiItem(QStringLiteral("Open")); }
inline KGuiItem quit() { return KGuiItem(QStringLiteral("Quit")); }
inline KGuiItem close() { return KGuiItem(QStringLiteral("Close")); }
inline KGuiItem find() { return KGuiItem(QStringLiteral("Find")); }
inline KGuiItem reset() { return KGuiItem(QStringLiteral("Reset")); }
inline KGuiItem insert() { return KGuiItem(QStringLiteral("Insert")); }
inline KGuiItem overwrite() { return KGuiItem(QStringLiteral("Overwrite")); }
inline KGuiItem print() { return KGuiItem(QStringLiteral("Print")); }
} // namespace KStandardGuiItem

#endif
