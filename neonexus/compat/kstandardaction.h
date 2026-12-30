#ifndef NEONEXUS_COMPAT_KSTANDARDACTION_H
#define NEONEXUS_COMPAT_KSTANDARDACTION_H

#include "kactioncollection.h"
#include <QAction>

namespace KStandardAction {
enum StandardAction {
    ActionNone = 0, Copy, Find, FindNext, FindPrev, SelectAll, Print, SaveAs, ZoomIn, ZoomOut, ActualSize
};
inline QAction *createAction(const QString &name, const QString &text, const QObject *recvr, const char *slot, QObject *parent) {
    auto *a = new QAction(text, parent);
    a->setObjectName(name);
    if (recvr && slot) QObject::connect(a, SIGNAL(triggered(bool)), recvr, slot);
    if (auto *col = qobject_cast<KActionCollection *>(parent)) col->addAction(name, a);
    return a;
}
inline QAction *find(const QObject *r, const char *s, QObject *p) { return createAction(QStringLiteral("edit_find"), QStringLiteral("Find"), r, s, p); }
inline QAction *findNext(const QObject *r, const char *s, QObject *p) { return createAction(QStringLiteral("edit_find_next"), QStringLiteral("Find Next"), r, s, p); }
inline QAction *findPrev(const QObject *r, const char *s, QObject *p) { return createAction(QStringLiteral("edit_find_prev"), QStringLiteral("Find Previous"), r, s, p); }
inline QAction *selectAll(const QObject *r, const char *s, QObject *p) { return createAction(QStringLiteral("edit_select_all"), QStringLiteral("Select All"), r, s, p); }
inline QAction *copy(const QObject *r, const char *s, QObject *p) { return createAction(QStringLiteral("edit_copy"), QStringLiteral("Copy"), r, s, p); }
inline QAction *print(const QObject *r, const char *s, QObject *p) { return createAction(QStringLiteral("file_print"), QStringLiteral("Print"), r, s, p); }
inline QAction *saveAs(const QObject *r, const char *s, QObject *p) { return createAction(QStringLiteral("file_save_as"), QStringLiteral("Save As"), r, s, p); }
inline QAction *zoomIn(const QObject *r, const char *s, QObject *p) { return createAction(QStringLiteral("view_zoom_in"), QStringLiteral("Zoom In"), r, s, p); }
inline QAction *zoomOut(const QObject *r, const char *s, QObject *p) { return createAction(QStringLiteral("view_zoom_out"), QStringLiteral("Zoom Out"), r, s, p); }
inline QAction *actualSize(const QObject *r, const char *s, QObject *p) { return createAction(QStringLiteral("view_actual_size"), QStringLiteral("Actual Size"), r, s, p); }
inline QAction *spelling(const QObject *r, const char *s, QObject *p) { return createAction(QStringLiteral("tools_spelling"), QStringLiteral("Check Spelling"), r, s, p); }
} // namespace KStandardAction

#endif
