#ifndef NEONEXUS_COMPAT_KBOOKMARKMANAGER_H
#define NEONEXUS_COMPAT_KBOOKMARKMANAGER_H

#include <QObject>
#include <QString>
#include <QUrl>

class KBookmarkGroup {
public:
    void addBookmark(const QString &, const QUrl &, const QString & = QString()) {}
};

class KBookmarkManager : public QObject {
    Q_OBJECT
public:
    static KBookmarkManager *userBookmarksManager() {
        static KBookmarkManager m;
        return &m;
    }
    KBookmarkGroup root() const { return {}; }
    void emitChanged(const KBookmarkGroup &) {}
};

#endif
