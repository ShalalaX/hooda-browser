#ifndef NEONEXUS_COMPAT_KPARTS_READONLYPART_H
#define NEONEXUS_COMPAT_KPARTS_READONLYPART_H

#include "part.h"
#include "../kio/jobclasses.h"
#include <QUrl>
#include <QMap>
#include <QString>

namespace KParts {

class OpenUrlArguments {
public:
    OpenUrlArguments() = default;
    bool reload() const { return m_reload; }
    void setReload(bool b) { m_reload = b; }
    int xOffset() const { return m_xOffset; }
    void setXOffset(int x) { m_xOffset = x; }
    int yOffset() const { return m_yOffset; }
    void setYOffset(int y) { m_yOffset = y; }
    QString mimeType() const { return m_mimeType; }
    void setMimeType(const QString &mime) { m_mimeType = mime; }
    bool actionRequestedByUser() const { return m_actionByUser; }
    void setActionRequestedByUser(bool b) { m_actionByUser = b; }
    QMap<QString, QString> &metaData() { return m_metaData; }
    const QMap<QString, QString> &metaData() const { return m_metaData; }

private:
    bool m_reload = false;
    int m_xOffset = 0;
    int m_yOffset = 0;
    bool m_actionByUser = true;
    QString m_mimeType;
    QMap<QString, QString> m_metaData;
};

class ReadOnlyPart : public Part {
    Q_OBJECT
public:
    explicit ReadOnlyPart(QObject *parent = nullptr) : Part(parent) {}
    ~ReadOnlyPart() override = default;

    virtual bool openUrl(const QUrl &url) { setUrl(url); return true; }
    virtual bool closeUrl() { return true; }
    QUrl url() const { return m_url; }
    OpenUrlArguments arguments() const { return m_arguments; }
    void setArguments(const OpenUrlArguments &args) { m_arguments = args; }
    void setProgressInfoEnabled(bool show) { m_showProgress = show; }
    bool isProgressInfoEnabled() const { return m_showProgress; }
    QString localFilePath() const { return m_localFilePath; }
    void setLocalFilePath(const QString &path) { m_localFilePath = path; }

    bool openStream(const QString &mimeType, const QUrl &url) { return doOpenStream(mimeType) && (setUrl(url), true); }
    bool writeStream(const QByteArray &data) { return doWriteStream(data); }
    bool closeStream() { return doCloseStream(); }

Q_SIGNALS:
    void started(KIO::Job *job);
    void completed();
    void completed(bool pendingAction);
    void canceled(const QString &errMsg);

protected:
    void setUrl(const QUrl &url) { m_url = url; }
    virtual bool openFile() { return false; }
    virtual bool doOpenStream(const QString &) { return false; }
    virtual bool doWriteStream(const QByteArray &) { return false; }
    virtual bool doCloseStream() { return false; }
    void guiActivateEvent(GUIActivateEvent *e) override { Part::guiActivateEvent(e); }

    QUrl m_url;
    QString m_localFilePath;
    OpenUrlArguments m_arguments;
    bool m_showProgress = true;
};

} // namespace KParts

#endif
