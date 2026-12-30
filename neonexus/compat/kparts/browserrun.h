#ifndef NEONEXUS_COMPAT_KPARTS_BROWSERRUN_H
#define NEONEXUS_COMPAT_KPARTS_BROWSERRUN_H

#include "browserextension.h"
#include "../kio/job.h"
#include "../kservice.h"
#include "../kmisc.h"

namespace KParts {

class BrowserRun : public KRun {
    Q_OBJECT
public:
    enum NonEmbeddableResult { Handled, NotHandled, Delayed };
    enum AskSaveResult { Save, Open, Cancel };

    BrowserRun(const QUrl &url, const OpenUrlArguments &args, const BrowserArguments &browserArgs,
               ReadOnlyPart *part, QWidget *window, bool = false, bool = false, bool = false)
        : KRun(url, window, false), m_url(url), m_args(args), m_browserArgs(browserArgs), m_part(part), m_window(window) {}

    QUrl url() const { return m_url; }
    OpenUrlArguments arguments() const { return m_args; }
    BrowserArguments browserArguments() const { return m_browserArgs; }
    ReadOnlyPart *part() const { return m_part; }
    QString suggestedFileName() const { return m_suggestedFileName; }
    QString contentDisposition() const { return QString(); }
    bool serverSuggestsSave() const { return false; }
    void setEnableExternalBrowser(bool) {}
    bool hasFinished() const { return m_finished; }
    void setFinished(bool b) { m_finished = b; }
    void abort() { m_finished = true; }
    void setJob(KIO::Job *) {}

    virtual void foundMimeType(const QString &) {}
    virtual void handleError(KJob *) {}
    virtual void scanFile() {}
    virtual void save(const QUrl &, const QString &) {}
    NonEmbeddableResult handleNonEmbeddable(const QString &, KService::Ptr * = nullptr) { return NotHandled; }

    static void saveUrlUsingKIO(const QUrl &, const QUrl &, QWidget *, const QMap<QString, QString> &) {}
    static bool isExecutable(const QString &) { return false; }
    static bool isTextExecutable(const QString &) { return false; }
    static AskSaveResult askSave(const QUrl &, KService::Ptr, const QString &, const QString & = QString()) { return Cancel; }

    enum Disposition { InlineDisposition, AttachmentDisposition };

protected:
    QUrl m_url;
    OpenUrlArguments m_args;
    BrowserArguments m_browserArgs;
    ReadOnlyPart *m_part = nullptr;
    QWidget *m_window = nullptr;
    QString m_suggestedFileName;
    bool m_finished = false;
};

} // namespace KParts

#endif
