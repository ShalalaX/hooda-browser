#ifndef NEONEXUS_COMPAT_KPARTS_TEXTEXTENSION_H
#define NEONEXUS_COMPAT_KPARTS_TEXTEXTENSION_H

#include "readonlypart.h"

namespace KParts {

class TextExtension : public QObject {
    Q_OBJECT
public:
    enum Format { PlainText, HTML };
    explicit TextExtension(ReadOnlyPart *parent) : QObject(parent) {}
    virtual bool hasSelection() const { return false; }
    virtual QString selectedText(Format) const { return QString(); }
    virtual QString completeText(Format) const { return QString(); }
    virtual int pageCount() const { return 1; }
    virtual int currentPage() const { return 0; }
    virtual QString pageText(Format) const { return QString(); }
    virtual bool findText(const QString &, int) const { return false; }
Q_SIGNALS:
    void selectionChanged();
};

} // namespace KParts

#endif
