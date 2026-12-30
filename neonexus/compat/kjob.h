#ifndef NEONEXUS_COMPAT_KJOB_H
#define NEONEXUS_COMPAT_KJOB_H

#include <QObject>
#include <QString>
#include <QWidget>

class KJobUiDelegate : public QObject {
    Q_OBJECT
public:
    explicit KJobUiDelegate(QObject *parent = nullptr) : QObject(parent) {}
    virtual void showErrorMessage() {}
    void setWindow(QWidget *w) { m_window = w; }
    QWidget *window() const { return m_window; }
    void setAutoErrorHandlingEnabled(bool) {}
    void setAutoWarningHandlingEnabled(bool) {}

private:
    QWidget *m_window = nullptr;
};

class KJob : public QObject {
    Q_OBJECT
public:
    enum KillVerbosity { Quietly, EmitResult };
    enum Unit { Bytes, Files, Directories };

    explicit KJob(QObject *parent = nullptr) : QObject(parent) {}
    ~KJob() override = default;

    int error() const { return m_error; }
    QString errorText() const { return m_errorText; }
    virtual QString errorString() const { return m_errorText; }
    bool isSuspended() const { return m_suspended; }

    virtual void start() {}
    virtual bool kill(KillVerbosity verbosity = Quietly) {
        if (verbosity == EmitResult) {
            Q_EMIT result(this);
        }
        deleteLater();
        return true;
    }
    virtual bool suspend() { m_suspended = true; return true; }
    virtual bool resume() { m_suspended = false; return true; }
    virtual bool exec() { return true; }

    KJobUiDelegate *uiDelegate() const { return m_uiDelegate; }
    void setUiDelegate(KJobUiDelegate *d) { m_uiDelegate = d; }
    void setAutoDelete(bool autoDelete) { m_autoDelete = autoDelete; }
    bool isAutoDelete() const { return m_autoDelete; }

    qulonglong processedAmount(Unit) const { return m_processed; }
    qulonglong totalAmount(Unit) const { return m_total; }
    unsigned long percent() const { return m_percent; }

Q_SIGNALS:
    void finished(KJob *job);
    void result(KJob *job);
    void percent(KJob *job, unsigned long percent);
    void processedSize(KJob *job, qulonglong size);
    void totalSize(KJob *job, qulonglong size);
    void infoMessage(KJob *job, const QString &plain, const QString &rich = QString());

protected:
    void setError(int errorCode) { m_error = errorCode; }
    void setErrorText(const QString &errorText) { m_errorText = errorText; }
    void setProcessedAmount(Unit, qulonglong amount) { m_processed = amount; }
    void setTotalAmount(Unit, qulonglong amount) { m_total = amount; }
    void emitResult() {
        Q_EMIT result(this);
        Q_EMIT finished(this);
        if (m_autoDelete) deleteLater();
    }

    int m_error = 0;
    QString m_errorText;
    bool m_suspended = false;
    bool m_autoDelete = true;
    qulonglong m_processed = 0;
    qulonglong m_total = 0;
    unsigned long m_percent = 0;
    KJobUiDelegate *m_uiDelegate = nullptr;
};

#endif // NEONEXUS_COMPAT_KJOB_H
