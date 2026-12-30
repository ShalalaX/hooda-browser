#ifndef NEONEXUS_COMPAT_KPARTS_HTMLEXTENSION_H
#define NEONEXUS_COMPAT_KPARTS_HTMLEXTENSION_H

#include "readonlypart.h"
#include "htmlsettingsinterface.h"

namespace KParts {

class HtmlExtension : public QObject {
    Q_OBJECT
public:
    explicit HtmlExtension(ReadOnlyPart *parent) : QObject(parent) {}
    ~HtmlExtension() override = default;

    virtual QUrl baseUrl() const = 0;
    virtual bool hasSelection() const { return false; }

    static HtmlExtension *childObject(QObject *obj) {
        return obj ? obj->findChild<HtmlExtension *>(QString(), Qt::FindDirectChildrenOnly) : nullptr;
    }
};

} // namespace KParts

#endif
