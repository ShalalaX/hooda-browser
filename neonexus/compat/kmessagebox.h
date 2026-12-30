#ifndef NEONEXUS_COMPAT_KMESSAGEBOX_H
#define NEONEXUS_COMPAT_KMESSAGEBOX_H

#include "kstandardguiitem.h"
#include <QMessageBox>
#include <QString>
#include <QStringList>
#include <QWidget>

namespace KMessageBox {

enum ButtonCode {
    Ok = 1,
    Cancel = 2,
    Yes = 3,
    No = 4,
    Continue = 5,
    PrimaryAction = 3,
    SecondaryAction = 4
};

enum Option {
    Notify = 1,
    AllowLink = 2,
    Dangerous = 4,
    PlainCaption = 8,
    NoExec = 16
};
Q_DECLARE_FLAGS(Options, Option)
Q_DECLARE_OPERATORS_FOR_FLAGS(Options)

inline void error(QWidget *parent, const QString &text, const QString &caption = QString(), Options = Notify) {
    if (parent) QMessageBox::critical(parent, caption.isEmpty() ? QStringLiteral("Neo Nexus") : caption, text);
}
inline void detailedError(QWidget *parent, const QString &text, const QString &details, const QString &caption = QString(), Options = Notify) {
    error(parent, text + QLatin1String("\n\n") + details, caption);
}
inline void information(QWidget *parent, const QString &text, const QString &caption = QString(), const QString & = QString(), Options = Notify) {
    if (parent) QMessageBox::information(parent, caption.isEmpty() ? QStringLiteral("Neo Nexus") : caption, text);
}
inline void sorry(QWidget *parent, const QString &text, const QString &caption = QString(), Options = Notify) {
    if (parent) QMessageBox::warning(parent, caption.isEmpty() ? QStringLiteral("Neo Nexus") : caption, text);
}
inline int questionYesNo(QWidget *parent, const QString &text, const QString &caption = QString(),
                         const KGuiItem & = KGuiItem(), const KGuiItem & = KGuiItem(),
                         const QString & = QString(), Options = Notify) {
    if (!parent) return No;
    return QMessageBox::question(parent, caption, text) == QMessageBox::Yes ? Yes : No;
}
inline int questionTwoActions(QWidget *parent, const QString &text, const QString &caption = QString(),
                              const KGuiItem & = KGuiItem(), const KGuiItem & = KGuiItem(),
                              const QString & = QString(), Options = Notify) {
    return questionYesNo(parent, text, caption) == Yes ? PrimaryAction : SecondaryAction;
}
inline int warningTwoActions(QWidget *parent, const QString &text, const QString &caption = QString(),
                             const KGuiItem & = KGuiItem(), const KGuiItem & = KGuiItem(),
                             const QString & = QString(), Options = Notify) {
    return questionTwoActions(parent, text, caption);
}
inline int warningContinueCancel(QWidget *parent, const QString &text, const QString &caption = QString(),
                                 const KGuiItem & = KGuiItem(), const KGuiItem & = KGuiItem(),
                                 const QString & = QString(), Options = Notify) {
    if (!parent) return Continue;
    return QMessageBox::warning(parent, caption, text, QMessageBox::Ok | QMessageBox::Cancel) == QMessageBox::Ok ? Continue : Cancel;
}
inline int warningContinueCancelList(QWidget *parent, const QString &text, const QStringList &list,
                                     const QString &caption = QString(),
                                     const KGuiItem & = KGuiItem(), const KGuiItem & = KGuiItem(),
                                     const QString & = QString(), Options = Notify) {
    return warningContinueCancel(parent, text + QLatin1Char('\n') + list.join(QLatin1Char('\n')), caption);
}

} // namespace KMessageBox

#endif
