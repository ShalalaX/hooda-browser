#ifndef NEONEXUS_JS_RUNTIME_H
#define NEONEXUS_JS_RUNTIME_H

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariant>
#include <QVector>

#include <quickjs.h>

class KHTMLPart;
class QTimer;
class QNetworkReply;

namespace DOM {
class Node;
class NodeImpl;
class Event;
class EventListener;
}

namespace NeoNexus {
namespace JS {

class ConsoleHub : public QObject {
    Q_OBJECT
public:
    static ConsoleHub &instance();
    void emitLog(KHTMLPart *part, const QString &level, const QString &message);

Q_SIGNALS:
    void messageLogged(KHTMLPart *part, const QString &level, const QString &message);

private:
    ConsoleHub() = default;
};

// Global toggle: true = NexusJS (QuickJS-ng ES2023+), false = legacy KJS (ES3/ES5)
bool isNexusJSEnabled();
void setNexusJSEnabled(bool enabled);

class Runtime : public QObject {
    Q_OBJECT
public:
    explicit Runtime(KHTMLPart *part, QObject *parent = nullptr);
    ~Runtime() override;

    void ensureInitialized();
    void clear();

    QVariant evaluate(const QString &filename, int baseLine, const QString &code,
                      DOM::NodeImpl *thisNode = nullptr);

    DOM::EventListener *createHTMLEventHandler(const QString &sourceUrl,
                                               const QString &name,
                                               const QString &code,
                                               DOM::NodeImpl *node);

    // Called from DevTools Console REPL
    QString evaluateForConsole(const QString &code);

    void pumpMicrotasks();
    void dispatchWindowEvent(const QString &eventName);

    KHTMLPart *part() const;
    JSContext *context() const { return m_ctx; }
    JSRuntime *jsRuntime() const { return m_rt; }

    JSValue wrapNode(DOM::NodeImpl *node);
    DOM::NodeImpl *unwrapNode(JSValueConst val) const;

    // Event listener management
    struct ListenerRecord {
        DOM::NodeImpl *target = nullptr;
        QString eventType;
        JSValue callback = JS_UNDEFINED;
        bool useCapture = false;
        DOM::EventListener *domListener = nullptr;
    };
    void registerEventListener(DOM::NodeImpl *target, const QString &type,
                               JSValueConst callback, bool useCapture);
    void unregisterEventListener(DOM::NodeImpl *target, const QString &type,
                                 JSValueConst callback, bool useCapture);
    void invokeListener(DOM::NodeImpl *target, JSValueConst callback, DOM::Event &evt);
    void invokeInlineHandler(DOM::NodeImpl *target, const QString &code,
                             const QString &sourceUrl, DOM::Event &evt);

    // Timers & Fetch
    int createTimer(JSValueConst callback, int delayMs, bool repeating);
    void cancelTimer(int id);
    void startFetch(const QString &url, const QString &method,
                    const QString &headersJson, const QByteArray &body,
                    JSValueConst resolveFn, JSValueConst rejectFn);

    void logConsole(const QString &level, const QString &text);
    void reportException(const QString &contextLabel);

    qint64 elapsedMs() const { return m_clock.elapsed(); }
    bool isExecutionTimedOut() const;
    QString currentScriptUrl() const { return m_currentScriptUrl; }

    static JSClassID nodeClassId();

private:
    void installGlobals();
    void installWebBootstrap();
    void clearTimersAndRequests();
    void clearListeners();

    QPointer<KHTMLPart> m_part;
    JSRuntime *m_rt = nullptr;
    JSContext *m_ctx = nullptr;
    JSValue m_nodeProto = JS_UNDEFINED;
    JSValue m_documentObj = JS_UNDEFINED;

    QElapsedTimer m_clock;
    QElapsedTimer m_evalGuard;
    bool m_evalGuardActive = false;

    int m_nextTimerId = 1;
    struct TimerEntry {
        QTimer *timer = nullptr;
        JSValue callback = JS_UNDEFINED;
        bool repeating = false;
    };
    QHash<int, TimerEntry> m_timers;

    struct FetchEntry {
        QPointer<QNetworkReply> reply;
        JSValue resolveFn = JS_UNDEFINED;
        JSValue rejectFn = JS_UNDEFINED;
    };
    QVector<FetchEntry *> m_fetches;
    QVector<ListenerRecord> m_listeners;
    QHash<QString, QString> m_sessionStorage;
    QString m_currentScriptUrl;
};

} // namespace JS
} // namespace NeoNexus

#endif // NEONEXUS_JS_RUNTIME_H
