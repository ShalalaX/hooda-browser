#ifndef NEONEXUS_COMPAT_KMISC_H
#define NEONEXUS_COMPAT_KMISC_H

#include <QDialog>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include "kio/global.h"
#include "kconfiggroup.h"
#include "klineedit.h"
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWidget>
#include <QDesktopServices>

class KDialog : public QDialog {
    Q_OBJECT
public:
    explicit KDialog(QWidget *parent = nullptr) : QDialog(parent) {}
};

class KDesktopFile {
public:
    explicit KDesktopFile(const QString &) {}
    bool hasLinkType() const { return false; }
    QString readUrl() const { return QString(); }
    QString readName() const { return QString(); }
    KConfigGroup desktopGroup() { return m_group; }
    void sync() {}
    static bool isDesktopFile(const QString &p) { return p.endsWith(QLatin1String(".desktop")); }
private:
    KConfigGroup m_group;
};

class KFileItem {
public:
    enum { Unknown = -1 };
    KFileItem() = default;
    explicit KFileItem(const QUrl &url, const QString &mime = QString(), mode_t = 0) : m_url(url), m_mime(mime) {}
    KFileItem(mode_t, mode_t, const QUrl &url, bool = false) : m_url(url) {}
    KFileItem(const KIO::UDSEntry &, const QUrl &url, bool = false, bool = false) : m_url(url) {}
    bool isNull() const { return !m_url.isValid(); }
    bool isFile() const { return m_url.isLocalFile() && QFileInfo(m_url.toLocalFile()).isFile(); }
    QUrl url() const { return m_url; }
    QString mimetype() const { return m_mime; }
    QString mimeComment() const { return m_mime; }
    QString name() const { return m_url.fileName(); }
    QString text() const { return m_url.toDisplayString(); }
    bool isLocalFile() const { return m_url.isLocalFile(); }
    QString localPath() const { return m_url.toLocalFile(); }
private:
    QUrl m_url;
    QString m_mime;
};

class KFileItemList : public QList<KFileItem> {
public:
    using QList<KFileItem>::QList;
};

class KFileMetaInfo {
public:
    explicit KFileMetaInfo(const QString & = QString()) {}
    bool isValid() const { return false; }
};

class KToolInvocation {
public:
    static void invokeBrowser(const QString &url) { QDesktopServices::openUrl(QUrl(url)); }
    static void invokeMailer(const QUrl &mailtoURL) { QDesktopServices::openUrl(mailtoURL); }
    static void invokeMailer(const QString &, const QString &, const QString &, const QString &, const QString &, const QString & = QString(), const QStringList & = {}) {}
    static int kdeinitExec(const QString &, const QStringList & = {}) { return 0; }
    static int startServiceByDesktopName(const QString &, const QStringList & = {}) { return 0; }
};

class KUriFilterData {
public:
    enum SearchFilterOption { SearchFilterOptionNone = 0 };
    explicit KUriFilterData(const QString &url = QString()) : m_uri(QUrl::fromUserInput(url)) {}
    explicit KUriFilterData(const QUrl &url) : m_uri(url) {}
    QUrl uri() const { return m_uri; }
    void setData(const QString &d) { m_uri = QUrl::fromUserInput(d); }
    void setCheckForExecutables(bool) {}
    void setAlternateSearchProviders(const QStringList &) {}
    void setAlternateDefaultSearchProvider(const QString &) {}
    QStringList preferredSearchProviders() const { return {}; }
    QString queryForPreferredSearchProvider(const QString &) const { return QString(); }
    QString iconNameForPreferredSearchProvider(const QString &) const { return QString(); }
    QString searchProvider() const { return QString(); }
    QString iconName() const { return QString(); }
    QString typedString() const { return m_uri.toString(); }
private:
    QUrl m_uri;
};

class KUriFilter {
public:
    enum SearchFilterType { NormalTextFilter = 1, WebShortcutFilter = 2 };
    Q_DECLARE_FLAGS(SearchFilterTypes, SearchFilterType)
    static KUriFilter *self() { static KUriFilter f; return &f; }
    bool filterUri(KUriFilterData &, const QStringList & = {}) { return true; }
    bool filterSearchUri(KUriFilterData &, SearchFilterTypes) { return false; }
    QUrl filteredUri(const QUrl &u, const QStringList & = {}) { return u; }
};
Q_DECLARE_OPERATORS_FOR_FLAGS(KUriFilter::SearchFilterTypes)

class KRun : public QObject {
    Q_OBJECT
public:
    enum RunFlag { DeleteTemporaryFiles = 1, RunExecutables = 2 };
    Q_DECLARE_FLAGS(RunFlags, RunFlag)
    KRun(const QUrl &url, QWidget *, bool = false) : m_krunUrl(url) {}
    QUrl url() const { return m_krunUrl; }
    virtual void foundMimeType(const QString &) {}
    void setPreferredService(const QString &) {}
    static bool displayOpenWithDialog(const QList<QUrl> &, QWidget *, bool = false, const QString & = QString()) { return false; }
    static bool runUrl(const QUrl &url, const QString &, QWidget *, RunFlags) {
        return QDesktopServices::openUrl(url);
    }
    static bool runUrl(const QUrl &url, const QString &, QWidget *, bool = false, bool = true) {
        return QDesktopServices::openUrl(url);
    }
    static bool runCommand(const QString &, QWidget *, const QString & = QString()) { return false; }
    static bool isExecutable(const QString &) { return false; }
private:
    QUrl m_krunUrl;
};
Q_DECLARE_OPERATORS_FOR_FLAGS(KRun::RunFlags)

namespace KShell {
inline QString tildeExpand(const QString &path) { return path; }
inline QString quoteArg(const QString &arg) { return arg; }
}

class KAcceleratorManager {
public:
    static void setNoAccel(QWidget *) {}
    static void manage(QWidget *) {}
};

namespace KFile {
enum Mode { File = 1, Directory = 2, Files = 4, ExistingOnly = 8, LocalOnly = 16 };
}

class KUrlCompletion : public QObject {
    Q_OBJECT
public:
    enum Mode { FileCompletion = 1, DirCompletion = 2, ExeCompletion = 3 };
    explicit KUrlCompletion(Mode = FileCompletion) {}
    void setMode(Mode) {}
    void setDir(const QUrl &) {}
};

class KUrlRequester : public QWidget {
    Q_OBJECT
public:
    explicit KUrlRequester(QWidget *parent = nullptr) : QWidget(parent) {
        auto *lay = new QHBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);
        m_edit = new KLineEdit(this);
        m_btn = new QPushButton(QStringLiteral("Browse..."), this);
        lay->addWidget(m_edit);
        lay->addWidget(m_btn);
        connect(m_edit, &QLineEdit::textChanged, this, &KUrlRequester::textChanged);
        connect(m_edit, &QLineEdit::returnPressed, this, QOverload<>::of(&KUrlRequester::returnPressed));
        connect(m_btn, &QPushButton::clicked, this, [this]() {
            QString f = QFileDialog::getOpenFileName(this);
            if (!f.isEmpty()) setUrl(QUrl::fromLocalFile(f));
        });
    }
    KLineEdit *lineEdit() const { return m_edit; }
    QPushButton *button() const { return m_btn; }
    QUrl url() const { return QUrl::fromUserInput(m_edit->text()); }
    QString text() const { return m_edit->text(); }
    void setUrl(const QUrl &u) { m_edit->setText(u.isLocalFile() ? u.toLocalFile() : u.toString()); }
    void setText(const QString &t) { m_edit->setText(t); }
    void setMode(int) {}
    void setFilter(const QString &) {}
    void clear() { m_edit->clear(); }
    KUrlCompletion *completionObject() { return &m_comp; }

Q_SIGNALS:
    void textChanged(const QString &);
    void urlSelected(const QUrl &);
    void returnPressed();
    void returnPressed(const QString &);
    void openFileDialog(KUrlRequester *);

private:
    KLineEdit *m_edit = nullptr;
    QPushButton *m_btn = nullptr;
    KUrlCompletion m_comp;
};

class KUrlLabel : public QLabel {
    Q_OBJECT
public:
    explicit KUrlLabel(QWidget *parent = nullptr) : QLabel(parent) {}
    explicit KUrlLabel(const QString &url, const QString &text = QString(), QWidget *parent = nullptr)
        : QLabel(text.isEmpty() ? url : text, parent), m_url(url) {}
    void setUrl(const QString &u) { m_url = u; }
    QString url() const { return m_url; }
    void setUseCursor(bool, QCursor * = nullptr) {}
Q_SIGNALS:
    void leftClickedUrl();
    void leftClickedUrl(const QString &url);
private:
    QString m_url;
};

namespace KUrlMimeData {
inline void setUrls(const QList<QUrl> &urls, const QList<QUrl> &, QMimeData *mimeData) {
    if (mimeData) mimeData->setUrls(urls);
}
inline QList<QUrl> urlsFromMimeData(const QMimeData *mimeData) {
    return mimeData ? mimeData->urls() : QList<QUrl>();
}
inline void setMetaData(const QMap<QString, QString> &, QMimeData *) {}
}

class KGlobalAccel {
public:
    static KGlobalAccel *self() { static KGlobalAccel g; return &g; }
};

class KSslInfoDialog : public QDialog {
    Q_OBJECT
public:
    explicit KSslInfoDialog(QWidget *parent = nullptr) : QDialog(parent) {}
    template <typename... Args>
    void setSslInfo(Args &&...) {}
    static QList<QList<int>> errorsFromString(const QString &) { return {}; }
};

class KPluginFactory : public QObject {
    Q_OBJECT
public:
    template <typename T>
    T *create(QWidget * = nullptr, QObject * = nullptr, const QVariantList & = {}) { return nullptr; }
    template <typename T>
    T *create(const QString &, QWidget * = nullptr, QObject * = nullptr, const QVariantList & = {}) { return nullptr; }
    template <typename T>
    T *create(QWidget *, QObject *, const QString &, const QVariantList & = {}) { return nullptr; }
};

class KPluginLoader {
public:
    explicit KPluginLoader(const QString &) {}
    template <typename T>
    explicit KPluginLoader(const T &) {}
    KPluginFactory *factory() const { return nullptr; }
    QString errorString() const { return QString(); }
};

class KSSLSettings {
public:
    explicit KSSLSettings(bool = false) {}
    bool warnOnEnter() const { return false; }
    bool warnOnLeave() const { return false; }
    bool warnOnMixed() const { return false; }
    bool warnOnUnencrypted() const { return false; }
    void setWarnOnUnencrypted(bool) {}
    void save() {}
};

#define K_PLUGIN_FACTORY(name, specs)
#define K_PLUGIN_FACTORY_WITH_JSON(name, json, specs)

#endif
