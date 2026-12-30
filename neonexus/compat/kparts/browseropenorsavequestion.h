#ifndef NEONEXUS_COMPAT_KPARTS_BROWSEROPENORSAVEQUESTION_H
#define NEONEXUS_COMPAT_KPARTS_BROWSEROPENORSAVEQUESTION_H

#include <QString>
#include <QUrl>
#include <QWidget>

namespace KParts {

class BrowserOpenOrSaveQuestion {
public:
    enum Result { Save, Open, Embed, Cancel };
    enum Feature { Basic = 0, AttachmentDisposition = 1, InlineDisposition = 2 };
    Q_DECLARE_FLAGS(Features, Feature)

    BrowserOpenOrSaveQuestion(QWidget *, const QUrl &, const QString &) {}
    void setSuggestedFileName(const QString &) {}
    void setFeatures(Features) {}
    Result askEmbedOrSave(int = 0) { return Cancel; }
    Result askOpenOrSave() { return Cancel; }
};

Q_DECLARE_OPERATORS_FOR_FLAGS(BrowserOpenOrSaveQuestion::Features)

} // namespace KParts

#endif
