#ifndef NEONEXUS_JS_RUNTIME_H
#define NEONEXUS_JS_RUNTIME_H

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>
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
    struct ContextOpaque {
        Runtime *runtime = nullptr;
        QString extensionId;
        bool isPopup = false;
        bool isContentScript = false;
        JSValue nodeProto = JS_UNDEFINED;
        JSValue documentObj = JS_UNDEFINED;
    };

    struct NodeWrapper {
        Runtime *rt = nullptr;
        DOM::NodeImpl *node = nullptr;
        bool detached = false;
    };

    explicit Runtime(KHTMLPart *part, QObject *parent = nullptr);
    ~Runtime() override;

    void ensureInitialized();
    void clear();

    QVariant evaluate(const QString &filename, int baseLine, const QString &code,
                      DOM::NodeImpl *thisNode = nullptr);

    // Execute an extension content script inside a per-extension isolated QuickJS context
    // with live DOM access, locked-down chrome/browser APIs (no tabs.*), and zero shared JS globals.
    QVariant evaluateContentScript(const QString &extId, const QString &filename, const QString &code);

    // Enable scoped chrome/browser APIs (including tabs.* if permitted) strictly for an extension popup page.
    void enableExtensionPopupApi(const QString &extId);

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
    JSValue wrapNodeInContext(JSContext *ctx, DOM::NodeImpl *node);
    DOM::NodeImpl *unwrapNode(JSValueConst val) const;
    void unregisterWrapper(NodeWrapper *w);

    // Private-window in-memory localStorage helpers
    bool hasPrivateStorageKey(const QString &fullKey) const;
    QString getPrivateStorageValue(const QString &fullKey) const;
    void setPrivateStorageValue(const QString &fullKey, const QString &value);
    void removePrivateStorageKey(const QString &fullKey);
    void clearPrivateStorageOrigin(const QString &originPrefix);

    // Event listener management
    struct ListenerRecord {
        DOM::NodeImpl *target = nullptr;
        QString eventType;
        JSContext *ctx = nullptr;
        JSValue callback = JS_UNDEFINED;
        bool useCapture = false;
        DOM::EventListener *domListener = nullptr;
    };
    void registerEventListener(JSContext *ctx, DOM::NodeImpl *target, const QString &type,
                               JSValueConst callback, bool useCapture);
    void unregisterEventListener(JSContext *ctx, DOM::NodeImpl *target, const QString &type,
                                 JSValueConst callback, bool useCapture);
    void invokeListener(JSContext *ctx, DOM::NodeImpl *target, JSValueConst callback, DOM::Event &evt);
    void invokeInlineHandler(DOM::NodeImpl *target, const QString &code,
                             const QString &sourceUrl, DOM::Event &evt);

    // Timers & Fetch
    int createTimer(JSContext *ctx, JSValueConst callback, int delayMs, bool repeating);
    void cancelTimer(int id);
    void startFetch(JSContext *ctx, const QString &url, const QString &method,
                    const QString &headersJson, const QByteArray &body,
                    const QString &credentials,
                    JSValueConst resolveFn, JSValueConst rejectFn);

    void logConsole(const QString &level, const QString &text);
    void reportException(const QString &contextLabel, JSContext *ctx = nullptr);

    qint64 elapsedMs() const { return m_clock.elapsed(); }
    bool isExecutionTimedOut() const;
    QString currentScriptUrl() const { return m_currentScriptUrl; }

    static JSClassID nodeClassId();
    static bool isForbiddenRequestHeader(const QByteArray &lowerHeaderName);
    static QString originOfUrl(const QUrl &url);

private:
    JSContext *createStandardContext(const QString &extId, bool isPopup, bool isContentScript);
    void installGlobals(JSContext *ctx, ContextOpaque *opaque);
    void installWebBootstrap(JSContext *ctx);
    void installExtensionApi(JSContext *ctx, const QString &extId, bool allowTabs);
    JSContext *ensureIsolatedWorld(const QString &extId);
    void detachAllWrappedNodes();
    void clearTimersAndRequests();
    void clearListeners();

    QPointer<KHTMLPart> m_part;
    JSRuntime *m_rt = nullptr;
    JSContext *m_ctx = nullptr;
    ContextOpaque *m_mainOpaque = nullptr;
    QHash<QString, JSContext *> m_isolatedWorlds;
    QVector<ContextOpaque *> m_contextOpaques;
    QSet<NodeWrapper *> m_liveWrappers;

    QElapsedTimer m_clock;
    QElapsedTimer m_evalGuard;
    bool m_evalGuardActive = false;

    int m_nextTimerId = 1;
    struct TimerEntry {
        QTimer *timer = nullptr;
        JSContext *ctx = nullptr;
        JSValue callback = JS_UNDEFINED;
        bool repeating = false;
    };
    QHash<int, TimerEntry> m_timers;

    struct FetchEntry {
        QPointer<QNetworkReply> reply;
        JSContext *ctx = nullptr;
        JSValue resolveFn = JS_UNDEFINED;
        JSValue rejectFn = JS_UNDEFINED;
        QByteArray buffer;
        bool tooLarge = false;
    };
    QVector<FetchEntry *> m_fetches;
    QVector<ListenerRecord> m_listeners;
    QHash<QString, QString> m_sessionStorage;
    QHash<QString, QString> m_privateLocalStorage;
    QString m_currentScriptUrl;
};

} // namespace JS
} // namespace NeoNexus

#endif // NEONEXUS_JS_RUNTIME_H
