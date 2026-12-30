#ifndef NEONEXUS_COMPAT_KBOOKMARKDIALOG_H
#define NEONEXUS_COMPAT_KBOOKMARKDIALOG_H
#include "kbookmarkmanager.h"
#include <QDialog>
class KBookmarkDialog : public QDialog {
    Q_OBJECT
public:
    KBookmarkDialog(KBookmarkManager *, QWidget *parent = nullptr) : QDialog(parent) {}
    void addBookmark(const QString &, const QUrl &, const QString & = QString()) {}
};
#endif
