#ifndef NEONEXUS_COMPAT_KPARTS_BROWSERHOSTEXTENSION_H
#define NEONEXUS_COMPAT_KPARTS_BROWSERHOSTEXTENSION_H

#include "readonlypart.h"
#include "browserextension.h"
#include <QList>
#include <QStringList>

namespace KParts {

class BrowserHostExtension : public QObject {
    Q_OBJECT
public:
    explicit BrowserHostExtension(ReadOnlyPart *parent) : QObject(parent) {}
    ~BrowserHostExtension() override = default;

    virtual QStringList frameNames() const { return {}; }
    virtual const QList<ReadOnlyPart *> frames() const { return {}; }
    virtual BrowserHostExtension *findFrameParent(ReadOnlyPart *, const QString &) { return nullptr; }
    virtual bool openUrlInFrame(const QUrl &, const OpenUrlArguments &, const BrowserArguments &) { return false; }

    static BrowserHostExtension *childObject(QObject *obj) {
        return obj ? obj->findChild<BrowserHostExtension *>(QString(), Qt::FindDirectChildrenOnly) : nullptr;
    }
};

} // namespace KParts

#endif
