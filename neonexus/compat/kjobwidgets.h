#ifndef NEONEXUS_COMPAT_KJOBWIDGETS_H
#define NEONEXUS_COMPAT_KJOBWIDGETS_H

#include "kjob.h"
#include <QWidget>

namespace KJobWidgets {
inline void setWindow(KJob *job, QWidget *widget) {
    if (job && job->uiDelegate()) {
        job->uiDelegate()->setWindow(widget);
    }
}
inline QWidget *window(KJob *job) {
    return (job && job->uiDelegate()) ? job->uiDelegate()->window() : nullptr;
}
} // namespace KJobWidgets

#endif // NEONEXUS_COMPAT_KJOBWIDGETS_H
