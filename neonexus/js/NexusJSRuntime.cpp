#include "NexusJSRuntime.h"

#include <ExtensionManager.h>
#include <khtml_part.h>
#include <khtmlview.h>
#include <kio/jobclasses.h>
#include <css/css_valueimpl.h>
#include <css/css_renderstyledeclarationimpl.h>
#include <dom/dom2_events.h>
#include <dom/html_document.h>
#include <html/html_documentimpl.h>
#include <html/html_elementimpl.h>
#include <html/html_formimpl.h>
#include <xml/dom2_eventsimpl.h>
#include <xml/dom_docimpl.h>
#include <xml/dom_elementimpl.h>
#include <xml/dom_nodeimpl.h>
#include <xml/dom_textimpl.h>

#include <QApplication>
#include <QByteArray>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QScreen>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <QUrl>

#include <atomic>
#include <cstring>

namespace NeoNexus {
namespace JS {

static std::atomic<bool> g_nexusJsEnabled{true};
static JSClassID g_nodeClassId = 0;

ConsoleHub &ConsoleHub::instance() {
    static ConsoleHub hub;
    return hub;
}

void ConsoleHub::emitLog(KHTMLPart *part, const QString &level, const QString &message) {
    if (qEnvironmentVariableIsSet("NEONEXUS_DEBUG_JS")) {
        qWarning("JS [%s] %s", qPrintable(level), qPrintable(message));
    }
    Q_EMIT messageLogged(part, level, message);
}

bool isNexusJSEnabled() {
    return g_nexusJsEnabled.load();
}

void setNexusJSEnabled(bool enabled) {
    g_nexusJsEnabled.store(enabled);
}

JSClassID Runtime::nodeClassId() {
    return g_nodeClassId;
}

// ---- Helpers ----

static QString jsToQString(JSContext *ctx, JSValueConst val) {
    size_t len = 0;
    const char *s = JS_ToCStringLen(ctx, &len, val);
    if (!s) return QString();
    QString out = QString::fromUtf8(s, static_cast<int>(len));
    JS_FreeCString(ctx, s);
    return out;
}

static JSValue qStringToJS(JSContext *ctx, const QString &str) {
    const QByteArray utf8 = str.toUtf8();
    return JS_NewStringLen(ctx, utf8.constData(), static_cast<size_t>(utf8.size()));
}

static Runtime::ContextOpaque *opaqueFromCtx(JSContext *ctx) {
    return ctx ? static_cast<Runtime::ContextOpaque *>(JS_GetContextOpaque(ctx)) : nullptr;
}

static Runtime *rtFromCtx(JSContext *ctx) {
    auto *op = opaqueFromCtx(ctx);
    return op ? op->runtime : nullptr;
}

static DOM::DocumentImpl *docImplFromCtx(JSContext *ctx) {
    Runtime *rt = rtFromCtx(ctx);
    if (!rt || !rt->part()) return nullptr;
    return static_cast<DOM::DocumentImpl *>(rt->part()->document().handle());
}

static DOM::HTMLDocumentImpl *htmlDocFromCtx(JSContext *ctx) {
    DOM::DocumentImpl *doc = docImplFromCtx(ctx);
    return (doc && doc->isHTMLDocument()) ? static_cast<DOM::HTMLDocumentImpl *>(doc) : nullptr;
}

static int interruptHandler(JSContext *, void *opaque) {
    auto *rt = static_cast<Runtime *>(opaque);
    return (rt && rt->isExecutionTimedOut()) ? 1 : 0;
}

static void nodeFinalizer(JSRuntime *, JSValue val) {
    auto *wrapper = static_cast<Runtime::NodeWrapper *>(JS_GetOpaque(val, g_nodeClassId));
    if (wrapper) {
        if (wrapper->rt) {
            wrapper->rt->unregisterWrapper(wrapper);
        }
        if (!wrapper->detached && wrapper->node) {
            wrapper->node->deref();
        }
        delete wrapper;
    }
}

static JSClassDef g_nodeClassDef = {
    "NexusDOMNode",
    nodeFinalizer,
    nullptr,
    nullptr,
    nullptr
};

// ---- DOM EventListener Bridges ----

class CallbackEventListener : public DOM::EventListener {
public:
    CallbackEventListener(Runtime *rt, JSContext *ctx, DOM::NodeImpl *target, JSValue callback)
        : m_rt(rt), m_ctx(ctx), m_target(target), m_callback(callback) {}

    void handleEvent(DOM::Event &evt) override {
        if (m_rt && m_ctx) {
            m_rt->invokeListener(m_ctx, m_target, m_callback, evt);
        }
    }

private:
    QPointer<Runtime> m_rt;
    JSContext *m_ctx = nullptr;
    DOM::NodeImpl *m_target = nullptr;
    JSValue m_callback = JS_UNDEFINED;
};

class InlineEventListener : public DOM::EventListener {
public:
    InlineEventListener(Runtime *rt, DOM::NodeImpl *target, const QString &code, const QString &url)
        : m_rt(rt), m_target(target), m_code(code), m_url(url) {}

    void handleEvent(DOM::Event &evt) override {
        if (m_rt) {
            m_rt->invokeInlineHandler(m_target, m_code, m_url, evt);
        }
    }

private:
    QPointer<Runtime> m_rt;
    DOM::NodeImpl *m_target = nullptr;
    QString m_code;
    QString m_url;
};

// ---- Native JS Callbacks: Console, Timers, Fetch, Encoding, Storage ----

static JSValue jsConsoleLogImpl(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv, int magic) {
    static const char *levels[] = { "log", "info", "warn", "error", "debug" };
    const QString level = QLatin1String(levels[(magic >= 0 && magic < 5) ? magic : 0]);
    QStringList parts;
    for (int i = 0; i < argc; ++i) {
        if (JS_IsObject(argv[i]) && !JS_IsFunction(ctx, argv[i])) {
            JSValue j = JS_JSONStringify(ctx, argv[i], JS_UNDEFINED, JS_UNDEFINED);
            if (!JS_IsException(j) && JS_IsString(j)) {
                parts.append(jsToQString(ctx, j));
                JS_FreeValue(ctx, j);
                continue;
            }
            JS_FreeValue(ctx, j);
        }
        parts.append(jsToQString(ctx, argv[i]));
    }
    if (auto *rt = rtFromCtx(ctx)) {
        rt->logConsole(level, parts.join(QLatin1Char(' ')));
    }
    return JS_UNDEFINED;
}

static JSValue jsSetTimerImpl(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv, int repeating) {
    auto *rt = rtFromCtx(ctx);
    if (!rt || argc < 1) return JS_NewInt32(ctx, 0);

    JSValue cb = JS_UNDEFINED;
    if (JS_IsFunction(ctx, argv[0])) {
        cb = JS_DupValue(ctx, argv[0]);
    } else {
        const QString code = jsToQString(ctx, argv[0]);
        const QByteArray wrapped = QStringLiteral("(function(){ %1 })").arg(code).toUtf8();
        cb = JS_Eval(ctx, wrapped.constData(), static_cast<size_t>(wrapped.size()),
                     "<timer>", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(cb)) {
            rt->reportException(QStringLiteral("setTimeout"));
            return JS_NewInt32(ctx, 0);
        }
    }

    int32_t delay = 0;
    if (argc >= 2) {
        JS_ToInt32(ctx, &delay, argv[1]);
    }
    int id = rt->createTimer(ctx, cb, qMax(0, delay), repeating != 0);
    JS_FreeValue(ctx, cb);
    return JS_NewInt32(ctx, id);
}

static JSValue jsClearTimer(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    if (rt && argc >= 1) {
        int32_t id = 0;
        if (JS_ToInt32(ctx, &id, argv[0]) == 0) {
            rt->cancelTimer(id);
        }
    }
    return JS_UNDEFINED;
}

static JSValue jsPerformanceNow(JSContext *ctx, JSValueConst, int, JSValueConst *) {
    auto *rt = rtFromCtx(ctx);
    return JS_NewFloat64(ctx, rt ? static_cast<double>(rt->elapsedMs()) : 0.0);
}

static JSValue jsAtob(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    if (argc < 1) return qStringToJS(ctx, QString());
    QByteArray raw = QByteArray::fromBase64(jsToQString(ctx, argv[0]).toLatin1());
    return JS_NewStringLen(ctx, raw.constData(), static_cast<size_t>(raw.size()));
}

static JSValue jsBtoa(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    if (argc < 1) return qStringToJS(ctx, QString());
    QByteArray b64 = jsToQString(ctx, argv[0]).toLatin1().toBase64();
    return JS_NewStringLen(ctx, b64.constData(), static_cast<size_t>(b64.size()));
}

static JSValue jsCryptoRandomBytes(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    if (argc < 1) return JS_UNDEFINED;
    size_t offset = 0, byteLen = 0, bpe = 0;
    JSValue buf = JS_GetTypedArrayBuffer(ctx, argv[0], &offset, &byteLen, &bpe);
    if (JS_IsException(buf)) return JS_EXCEPTION;
    size_t totalSize = 0;
    uint8_t *ptr = JS_GetArrayBuffer(ctx, &totalSize, buf);
    if (ptr && offset + byteLen <= totalSize) {
        auto *rng = QRandomGenerator::system();
        for (size_t i = 0; i < byteLen; ++i) {
            ptr[offset + i] = static_cast<uint8_t>(rng->bounded(256));
        }
    }
    JS_FreeValue(ctx, buf);
    return JS_DupValue(ctx, argv[0]);
}

static JSValue jsNativeFetch(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    if (!rt || argc < 6) return JS_UNDEFINED;
    const QString url = jsToQString(ctx, argv[0]);
    const QString method = jsToQString(ctx, argv[1]);
    const QString headersJson = jsToQString(ctx, argv[2]);
    QByteArray body;
    if (!JS_IsNull(argv[3]) && !JS_IsUndefined(argv[3])) {
        body = jsToQString(ctx, argv[3]).toUtf8();
    }
    QString credentials = QStringLiteral("same-origin");
    if (argc >= 7 && !JS_IsNull(argv[6]) && !JS_IsUndefined(argv[6])) {
        const QString c = jsToQString(ctx, argv[6]).trimmed().toLower();
        if (c == QLatin1String("omit") || c == QLatin1String("include") || c == QLatin1String("same-origin")) {
            credentials = c;
        }
    }
    rt->startFetch(ctx, url, method, headersJson, body, credentials, argv[4], argv[5]);
    return JS_UNDEFINED;
}

static QString originKey(JSContext *ctx) {
    auto *rt = rtFromCtx(ctx);
    if (!rt || !rt->part()) return QStringLiteral("default");
    const QUrl u = rt->part()->url();
    if (!u.host().isEmpty()) {
        return QStringLiteral("%1_%2_%3").arg(u.scheme(), u.host()).arg(u.port(0));
    }
    return QStringLiteral("local");
}

static JSValue jsStorageGet(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv, int isLocal) {
    if (argc < 1) return JS_NULL;
    const QString key = jsToQString(ctx, argv[0]);
    if (isLocal) {
        auto *rt = rtFromCtx(ctx);
        const QString fullKey = originKey(ctx) + QLatin1Char('/') + key;
        if (rt && rt->part() && rt->part()->isPrivateBrowsing()) {
            if (!rt->hasPrivateStorageKey(fullKey)) return JS_NULL;
            return qStringToJS(ctx, rt->getPrivateStorageValue(fullKey));
        }
        QSettings s(QStringLiteral("NeoNexus"), QStringLiteral("LocalStorage"));
        if (!s.contains(fullKey)) return JS_NULL;
        return qStringToJS(ctx, s.value(fullKey).toString());
    }
    Q_UNUSED(key);
    return JS_NULL;
}

static JSValue jsStorageSet(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv, int isLocal) {
    if (argc < 2) return JS_UNDEFINED;
    if (isLocal) {
        auto *rt = rtFromCtx(ctx);
        const QString fullKey = originKey(ctx) + QLatin1Char('/') + jsToQString(ctx, argv[0]);
        const QString val = jsToQString(ctx, argv[1]);
        if (rt && rt->part() && rt->part()->isPrivateBrowsing()) {
            rt->setPrivateStorageValue(fullKey, val);
            return JS_UNDEFINED;
        }
        QSettings s(QStringLiteral("NeoNexus"), QStringLiteral("LocalStorage"));
        s.setValue(fullKey, val);
    }
    return JS_UNDEFINED;
}

static JSValue jsStorageRemove(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv, int isLocal) {
    if (argc < 1) return JS_UNDEFINED;
    if (isLocal) {
        auto *rt = rtFromCtx(ctx);
        const QString fullKey = originKey(ctx) + QLatin1Char('/') + jsToQString(ctx, argv[0]);
        if (rt && rt->part() && rt->part()->isPrivateBrowsing()) {
            rt->removePrivateStorageKey(fullKey);
            return JS_UNDEFINED;
        }
        QSettings s(QStringLiteral("NeoNexus"), QStringLiteral("LocalStorage"));
        s.remove(fullKey);
    }
    return JS_UNDEFINED;
}

static JSValue jsStorageClear(JSContext *ctx, JSValueConst, int, JSValueConst *, int isLocal) {
    if (isLocal) {
        auto *rt = rtFromCtx(ctx);
        const QString orig = originKey(ctx);
        if (rt && rt->part() && rt->part()->isPrivateBrowsing()) {
            rt->clearPrivateStorageOrigin(orig + QLatin1Char('/'));
            return JS_UNDEFINED;
        }
        QSettings s(QStringLiteral("NeoNexus"), QStringLiteral("LocalStorage"));
        s.beginGroup(orig);
        s.remove(QString());
        s.endGroup();
    }
    return JS_UNDEFINED;
}

static JSValue jsWindowAlert(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const QString msg = argc > 0 ? jsToQString(ctx, argv[0]) : QString();
    auto *rt = rtFromCtx(ctx);
    if (rt) rt->logConsole(QStringLiteral("info"), QStringLiteral("[alert] ") + msg);
    if (QApplication::platformName() != QLatin1String("offscreen")) {
        QMessageBox::information(rt && rt->part() ? rt->part()->widget() : nullptr,
                                 QStringLiteral("Hooda"), msg);
    }
    return JS_UNDEFINED;
}

static JSValue jsWindowConfirm(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const QString msg = argc > 0 ? jsToQString(ctx, argv[0]) : QString();
    if (QApplication::platformName() == QLatin1String("offscreen")) {
        return JS_TRUE;
    }
    auto *rt = rtFromCtx(ctx);
    auto res = QMessageBox::question(rt && rt->part() ? rt->part()->widget() : nullptr,
                                     QStringLiteral("Hooda"), msg);
    return JS_NewBool(ctx, res == QMessageBox::Yes);
}

static JSValue jsWindowPrompt(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const QString msg = argc > 0 ? jsToQString(ctx, argv[0]) : QString();
    const QString def = argc > 1 ? jsToQString(ctx, argv[1]) : QString();
    if (QApplication::platformName() == QLatin1String("offscreen")) {
        return qStringToJS(ctx, def);
    }
    auto *rt = rtFromCtx(ctx);
    bool ok = false;
    QString val = QInputDialog::getText(rt && rt->part() ? rt->part()->widget() : nullptr,
                                        QStringLiteral("Hooda"), msg, QLineEdit::Normal, def, &ok);
    return ok ? qStringToJS(ctx, val) : JS_NULL;
}

static JSValue jsLocationGetHref(JSContext *ctx, JSValueConst, int, JSValueConst *) {
    auto *rt = rtFromCtx(ctx);
    return qStringToJS(ctx, (rt && rt->part()) ? rt->part()->url().toString() : QStringLiteral("about:blank"));
}

static JSValue jsLocationNavigate(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    if (rt && rt->part() && argc >= 1) {
        QUrl base = rt->part()->url();
        QUrl target = base.resolved(QUrl(jsToQString(ctx, argv[0])));
        if (target.isValid()) {
            KParts::OpenUrlArguments args;
            KParts::BrowserArguments bargs;
            Q_EMIT rt->part()->browserExtension()->openUrlRequest(target, args, bargs);
        }
    }
    return JS_UNDEFINED;
}

static JSValue jsWindowScrollTo(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    if (rt && rt->part() && rt->part()->view() && argc >= 2) {
        int32_t x = 0, y = 0;
        JS_ToInt32(ctx, &x, argv[0]);
        JS_ToInt32(ctx, &y, argv[1]);
        rt->part()->view()->setContentsPos(x, y);
    }
    return JS_UNDEFINED;
}

static JSValue jsWindowMetrics(JSContext *ctx, JSValueConst, int magic) {
    auto *rt = rtFromCtx(ctx);
    auto *view = (rt && rt->part()) ? rt->part()->view() : nullptr;
    switch (magic) {
    case 0: return JS_NewInt32(ctx, view ? view->visibleWidth() : 1024);
    case 1: return JS_NewInt32(ctx, view ? view->visibleHeight() : 768);
    case 2: return JS_NewInt32(ctx, view ? view->contentsX() : 0);
    case 3: return JS_NewInt32(ctx, view ? view->contentsY() : 0);
    default: return JS_NewInt32(ctx, 0);
    }
}

// ---- DOM Node & Element Native Methods ----

static DOM::NodeImpl *thisNode(JSContext *ctx, JSValueConst thisVal) {
    auto *rt = rtFromCtx(ctx);
    return rt ? rt->unwrapNode(thisVal) : nullptr;
}

static DOM::ElementImpl *thisElement(JSContext *ctx, JSValueConst thisVal) {
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    return (n && n->isElementNode()) ? static_cast<DOM::ElementImpl *>(n) : nullptr;
}

static JSValue nodeListToJSArray(JSContext *ctx, DOM::NodeListImpl *list) {
    JSValue arr = JS_NewArray(ctx);
    auto *rt = rtFromCtx(ctx);
    if (!list || !rt) return arr;
    const unsigned long len = list->length();
    for (unsigned long i = 0; i < len; ++i) {
        JS_SetPropertyUint32(ctx, arr, static_cast<uint32_t>(i), rt->wrapNodeInContext(ctx, list->item(i)));
    }
    return arr;
}

static JSValue jsNodeGetProp(JSContext *ctx, JSValueConst thisVal, int magic) {
    auto *rt = rtFromCtx(ctx);
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (!n || !rt) return JS_UNDEFINED;

    switch (magic) {
    case 0: return JS_NewInt32(ctx, n->nodeType());
    case 1: return qStringToJS(ctx, n->nodeName().string());
    case 2: return n->isElementNode() ? qStringToJS(ctx, n->nodeName().string().toUpper()) : JS_UNDEFINED;
    case 3: return qStringToJS(ctx, n->textContent().string());
    case 4: {
        if (n->isHTMLElement()) {
            return qStringToJS(ctx, static_cast<DOM::HTMLElementImpl *>(n)->innerHTML().string());
        }
        return qStringToJS(ctx, QString());
    }
    case 5: {
        if (n->isHTMLElement()) {
            return qStringToJS(ctx, static_cast<DOM::HTMLElementImpl *>(n)->innerText().string());
        }
        return qStringToJS(ctx, n->textContent().string());
    }
    case 6: return rt->wrapNodeInContext(ctx, n->parentNode());
    case 7: {
        DOM::NodeImpl *p = n->parentNode();
        return (p && p->isElementNode()) ? rt->wrapNodeInContext(ctx, p) : JS_NULL;
    }
    case 8: return rt->wrapNodeInContext(ctx, n->firstChild());
    case 9: return rt->wrapNodeInContext(ctx, n->lastChild());
    case 10: return rt->wrapNodeInContext(ctx, n->nextSibling());
    case 11: return rt->wrapNodeInContext(ctx, n->previousSibling());
    case 12: { // childNodes
        JSValue arr = JS_NewArray(ctx);
        uint32_t i = 0;
        for (DOM::NodeImpl *c = n->firstChild(); c; c = c->nextSibling()) {
            JS_SetPropertyUint32(ctx, arr, i++, rt->wrapNodeInContext(ctx, c));
        }
        return arr;
    }
    case 13: { // children (element children only)
        JSValue arr = JS_NewArray(ctx);
        uint32_t i = 0;
        for (DOM::NodeImpl *c = n->firstChild(); c; c = c->nextSibling()) {
            if (c->isElementNode()) {
                JS_SetPropertyUint32(ctx, arr, i++, rt->wrapNodeInContext(ctx, c));
            }
        }
        return arr;
    }
    case 14: { // id
        if (auto *el = thisElement(ctx, thisVal)) {
            return qStringToJS(ctx, el->getAttribute(DOM::DOMString("id")).string());
        }
        return qStringToJS(ctx, QString());
    }
    case 15: { // className
        if (auto *el = thisElement(ctx, thisVal)) {
            return qStringToJS(ctx, el->getAttribute(DOM::DOMString("class")).string());
        }
        return qStringToJS(ctx, QString());
    }
    case 16: { // value
        if (n->id() == ID_INPUT) {
            return qStringToJS(ctx, static_cast<DOM::HTMLInputElementImpl *>(n)->value().string());
        } else if (n->id() == ID_TEXTAREA) {
            return qStringToJS(ctx, static_cast<DOM::HTMLTextAreaElementImpl *>(n)->value().string());
        } else if (n->id() == ID_SELECT) {
            return qStringToJS(ctx, static_cast<DOM::HTMLSelectElementImpl *>(n)->value().string());
        } else if (auto *el = thisElement(ctx, thisVal)) {
            return qStringToJS(ctx, el->getAttribute(DOM::DOMString("value")).string());
        }
        return qStringToJS(ctx, QString());
    }
    case 17: { // checked
        if (n->id() == ID_INPUT) {
            return JS_NewBool(ctx, static_cast<DOM::HTMLInputElementImpl *>(n)->checked());
        }
        return JS_FALSE;
    }
    case 18: { // disabled
        if (auto *el = thisElement(ctx, thisVal)) {
            return JS_NewBool(ctx, el->hasAttribute(DOM::DOMString("disabled")));
        }
        return JS_FALSE;
    }
    case 19: { // href
        if (auto *el = thisElement(ctx, thisVal)) {
            QString raw = el->getAttribute(DOM::DOMString("href")).string();
            if (rt->part() && !raw.isEmpty()) {
                return qStringToJS(ctx, rt->part()->url().resolved(QUrl(raw)).toString());
            }
            return qStringToJS(ctx, raw);
        }
        return qStringToJS(ctx, QString());
    }
    case 20: { // src
        if (auto *el = thisElement(ctx, thisVal)) {
            QString raw = el->getAttribute(DOM::DOMString("src")).string();
            if (rt->part() && !raw.isEmpty()) {
                return qStringToJS(ctx, rt->part()->url().resolved(QUrl(raw)).toString());
            }
            return qStringToJS(ctx, raw);
        }
        return qStringToJS(ctx, QString());
    }
    case 21: return qStringToJS(ctx, n->nodeValue().string());
    case 22: { // offsetWidth
        QRect r = n->getRect();
        return JS_NewInt32(ctx, r.width());
    }
    case 23: { // offsetHeight
        QRect r = n->getRect();
        return JS_NewInt32(ctx, r.height());
    }
    case 24: { // firstElementChild
        for (DOM::NodeImpl *c = n->firstChild(); c; c = c->nextSibling()) {
            if (c->isElementNode()) return rt->wrapNodeInContext(ctx, c);
        }
        return JS_NULL;
    }
    case 25: { // nextElementSibling
        for (DOM::NodeImpl *s = n->nextSibling(); s; s = s->nextSibling()) {
            if (s->isElementNode()) return rt->wrapNodeInContext(ctx, s);
        }
        return JS_NULL;
    }
    case 26: { // previousElementSibling
        for (DOM::NodeImpl *s = n->previousSibling(); s; s = s->previousSibling()) {
            if (s->isElementNode()) return rt->wrapNodeInContext(ctx, s);
        }
        return JS_NULL;
    }
    case 27: { // lastElementChild
        for (DOM::NodeImpl *c = n->lastChild(); c; c = c->previousSibling()) {
            if (c->isElementNode()) return rt->wrapNodeInContext(ctx, c);
        }
        return JS_NULL;
    }
    case 28: { // type
        if (auto *el = thisElement(ctx, thisVal)) {
            return qStringToJS(ctx, el->getAttribute(DOM::DOMString("type")).string());
        }
        return qStringToJS(ctx, QString());
    }
    case 29: { // name
        if (auto *el = thisElement(ctx, thisVal)) {
            return qStringToJS(ctx, el->getAttribute(DOM::DOMString("name")).string());
        }
        return qStringToJS(ctx, QString());
    }
    default:
        return JS_UNDEFINED;
    }
}

static JSValue jsNodeSetProp(JSContext *ctx, JSValueConst thisVal, JSValueConst val, int magic) {
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (!n) return JS_UNDEFINED;
    int ec = 0;

    switch (magic) {
    case 3: // textContent
        n->setTextContent(DOM::DOMString(jsToQString(ctx, val)), ec);
        break;
    case 4: // innerHTML
        if (n->isHTMLElement()) {
            static_cast<DOM::HTMLElementImpl *>(n)->setInnerHTML(DOM::DOMString(jsToQString(ctx, val)), ec);
        }
        break;
    case 5: // innerText
        if (n->isHTMLElement()) {
            static_cast<DOM::HTMLElementImpl *>(n)->setInnerText(DOM::DOMString(jsToQString(ctx, val)), ec);
        } else {
            n->setTextContent(DOM::DOMString(jsToQString(ctx, val)), ec);
        }
        break;
    case 14: // id
        if (auto *el = thisElement(ctx, thisVal)) {
            el->setAttribute(DOM::DOMString("id"), DOM::DOMString(jsToQString(ctx, val)), ec);
        }
        break;
    case 15: // className
        if (auto *el = thisElement(ctx, thisVal)) {
            el->setAttribute(DOM::DOMString("class"), DOM::DOMString(jsToQString(ctx, val)), ec);
        }
        break;
    case 16: // value
        if (n->id() == ID_INPUT) {
            static_cast<DOM::HTMLInputElementImpl *>(n)->setValue(DOM::DOMString(jsToQString(ctx, val)));
        } else if (n->id() == ID_TEXTAREA) {
            static_cast<DOM::HTMLTextAreaElementImpl *>(n)->setValue(DOM::DOMString(jsToQString(ctx, val)));
        } else if (n->id() == ID_SELECT) {
            DOM::DOMString s(jsToQString(ctx, val));
            static_cast<DOM::HTMLSelectElementImpl *>(n)->setValue(s.implementation());
        } else if (auto *el = thisElement(ctx, thisVal)) {
            el->setAttribute(DOM::DOMString("value"), DOM::DOMString(jsToQString(ctx, val)), ec);
        }
        break;
    case 17: // checked
        if (n->id() == ID_INPUT) {
            static_cast<DOM::HTMLInputElementImpl *>(n)->setChecked(JS_ToBool(ctx, val) != 0);
        }
        break;
    case 18: // disabled
        if (auto *el = thisElement(ctx, thisVal)) {
            if (JS_ToBool(ctx, val)) {
                el->setAttribute(DOM::DOMString("disabled"), DOM::DOMString("disabled"), ec);
            } else {
                el->removeAttribute(DOM::DOMString("disabled"), ec);
            }
        }
        break;
    case 19: // href
        if (auto *el = thisElement(ctx, thisVal)) {
            el->setAttribute(DOM::DOMString("href"), DOM::DOMString(jsToQString(ctx, val)), ec);
        }
        break;
    case 20: // src
        if (auto *el = thisElement(ctx, thisVal)) {
            el->setAttribute(DOM::DOMString("src"), DOM::DOMString(jsToQString(ctx, val)), ec);
        }
        break;
    case 21: // nodeValue
        n->setNodeValue(DOM::DOMString(jsToQString(ctx, val)), ec);
        break;
    case 28: // type
        if (auto *el = thisElement(ctx, thisVal)) {
            el->setAttribute(DOM::DOMString("type"), DOM::DOMString(jsToQString(ctx, val)), ec);
        }
        break;
    case 29: // name
        if (auto *el = thisElement(ctx, thisVal)) {
            el->setAttribute(DOM::DOMString("name"), DOM::DOMString(jsToQString(ctx, val)), ec);
        }
        break;
    default:
        break;
    }

    if (auto *doc = docImplFromCtx(ctx)) {
        doc->updateRendering();
    }
    return JS_UNDEFINED;
}

static JSValue jsNodeGetAttribute(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *el = thisElement(ctx, thisVal);
    if (!el || argc < 1) return JS_NULL;
    DOM::DOMString name(jsToQString(ctx, argv[0]));
    if (!el->hasAttribute(name)) return JS_NULL;
    return qStringToJS(ctx, el->getAttribute(name).string());
}

static JSValue jsNodeSetAttribute(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *el = thisElement(ctx, thisVal);
    if (!el || argc < 2) return JS_UNDEFINED;
    int ec = 0;
    el->setAttribute(DOM::DOMString(jsToQString(ctx, argv[0])),
                     DOM::DOMString(jsToQString(ctx, argv[1])), ec);
    if (auto *doc = docImplFromCtx(ctx)) doc->updateRendering();
    return JS_UNDEFINED;
}

static JSValue jsNodeRemoveAttribute(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *el = thisElement(ctx, thisVal);
    if (!el || argc < 1) return JS_UNDEFINED;
    int ec = 0;
    el->removeAttribute(DOM::DOMString(jsToQString(ctx, argv[0])), ec);
    if (auto *doc = docImplFromCtx(ctx)) doc->updateRendering();
    return JS_UNDEFINED;
}

static JSValue jsNodeHasAttribute(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *el = thisElement(ctx, thisVal);
    if (!el || argc < 1) return JS_FALSE;
    return JS_NewBool(ctx, el->hasAttribute(DOM::DOMString(jsToQString(ctx, argv[0]))));
}

static JSValue jsNodeAppendChild(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    DOM::NodeImpl *parent = thisNode(ctx, thisVal);
    DOM::NodeImpl *child = (rt && argc >= 1) ? rt->unwrapNode(argv[0]) : nullptr;
    if (!parent || !child) return JS_NULL;
    int ec = 0;
    parent->appendChild(child, ec);
    if (auto *doc = docImplFromCtx(ctx)) doc->updateRendering();
    return JS_DupValue(ctx, argv[0]);
}

static JSValue jsNodeInsertBefore(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    DOM::NodeImpl *parent = thisNode(ctx, thisVal);
    DOM::NodeImpl *child = (rt && argc >= 1) ? rt->unwrapNode(argv[0]) : nullptr;
    DOM::NodeImpl *ref = (rt && argc >= 2) ? rt->unwrapNode(argv[1]) : nullptr;
    if (!parent || !child) return JS_NULL;
    int ec = 0;
    parent->insertBefore(child, ref, ec);
    if (auto *doc = docImplFromCtx(ctx)) doc->updateRendering();
    return JS_DupValue(ctx, argv[0]);
}

static JSValue jsNodeRemoveChild(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    DOM::NodeImpl *parent = thisNode(ctx, thisVal);
    DOM::NodeImpl *child = (rt && argc >= 1) ? rt->unwrapNode(argv[0]) : nullptr;
    if (!parent || !child) return JS_NULL;
    int ec = 0;
    parent->removeChild(child, ec);
    if (auto *doc = docImplFromCtx(ctx)) doc->updateRendering();
    return JS_DupValue(ctx, argv[0]);
}

static JSValue jsNodeRemove(JSContext *ctx, JSValueConst thisVal, int, JSValueConst *) {
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (n && n->parentNode()) {
        int ec = 0;
        n->parentNode()->removeChild(n, ec);
        if (auto *doc = docImplFromCtx(ctx)) doc->updateRendering();
    }
    return JS_UNDEFINED;
}

static JSValue jsNodeCloneNode(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (!n || !rt) return JS_NULL;
    bool deep = (argc >= 1) ? (JS_ToBool(ctx, argv[0]) != 0) : false;
    WTF::PassRefPtr<DOM::NodeImpl> cloned = n->cloneNode(deep);
    return rt->wrapNodeInContext(ctx, cloned.get());
}

static JSValue jsNodeContains(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    DOM::NodeImpl *other = (rt && argc >= 1) ? rt->unwrapNode(argv[0]) : nullptr;
    if (!n || !other) return JS_FALSE;
    for (DOM::NodeImpl *cur = other; cur; cur = cur->parentNode()) {
        if (cur == n) return JS_TRUE;
    }
    return JS_FALSE;
}

static JSValue jsNodeQuerySelector(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (!n || !rt || argc < 1) return JS_NULL;
    int ec = 0;
    WTF::PassRefPtr<DOM::ElementImpl> found = n->querySelector(DOM::DOMString(jsToQString(ctx, argv[0])), ec);
    return rt->wrapNodeInContext(ctx, found.get());
}

static JSValue jsNodeQuerySelectorAll(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (!n || argc < 1) return JS_NewArray(ctx);
    int ec = 0;
    WTF::PassRefPtr<DOM::NodeListImpl> list = n->querySelectorAll(DOM::DOMString(jsToQString(ctx, argv[0])), ec);
    return nodeListToJSArray(ctx, list.get());
}

static JSValue jsNodeGetElementsByTagName(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (!n || argc < 1) return JS_NewArray(ctx);
    WTF::PassRefPtr<DOM::NodeListImpl> list = n->getElementsByTagName(DOM::DOMString(jsToQString(ctx, argv[0])));
    return nodeListToJSArray(ctx, list.get());
}

static JSValue jsNodeGetElementsByClassName(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (!n || argc < 1) return JS_NewArray(ctx);
    WTF::PassRefPtr<DOM::NodeListImpl> list = n->getElementsByClassName(DOM::DOMString(jsToQString(ctx, argv[0])));
    return nodeListToJSArray(ctx, list.get());
}

static JSValue jsNodeFocus(JSContext *ctx, JSValueConst thisVal, int, JSValueConst *) {
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (auto *doc = docImplFromCtx(ctx)) {
        if (n) doc->setFocusNode(n);
    }
    return JS_UNDEFINED;
}

static JSValue jsNodeBlur(JSContext *ctx, JSValueConst thisVal, int, JSValueConst *) {
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (auto *doc = docImplFromCtx(ctx)) {
        if (doc->focusNode() == n) doc->setFocusNode(nullptr);
    }
    return JS_UNDEFINED;
}

static JSValue jsNodeClick(JSContext *ctx, JSValueConst thisVal, int, JSValueConst *) {
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (n && n->id() == ID_INPUT) {
        static_cast<DOM::HTMLInputElementImpl *>(n)->click();
    } else if (n) {
        int ec = 0;
        DOM::MouseEventImpl *ev = new DOM::MouseEventImpl(
            DOM::EventImpl::CLICK_EVENT, true, true, nullptr, 1,
            0, 0, 0, 0, 0, 0, false, false, false, false, 0, nullptr);
        ev->ref();
        n->dispatchEvent(ev, ec, true);
        ev->deref();
    }
    return JS_UNDEFINED;
}

static JSValue jsNodeSubmit(JSContext *ctx, JSValueConst thisVal, int, JSValueConst *) {
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (n && n->id() == ID_FORM) {
        static_cast<DOM::HTMLFormElementImpl *>(n)->submit();
    }
    return JS_UNDEFINED;
}

static JSValue jsNodeGetBoundingClientRect(JSContext *ctx, JSValueConst thisVal, int, JSValueConst *) {
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    QRect r = n ? n->getRect() : QRect();
    JSValue obj = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, obj, "x", JS_NewInt32(ctx, r.x()));
    JS_SetPropertyStr(ctx, obj, "y", JS_NewInt32(ctx, r.y()));
    JS_SetPropertyStr(ctx, obj, "left", JS_NewInt32(ctx, r.left()));
    JS_SetPropertyStr(ctx, obj, "top", JS_NewInt32(ctx, r.top()));
    JS_SetPropertyStr(ctx, obj, "right", JS_NewInt32(ctx, r.x() + r.width()));
    JS_SetPropertyStr(ctx, obj, "bottom", JS_NewInt32(ctx, r.y() + r.height()));
    JS_SetPropertyStr(ctx, obj, "width", JS_NewInt32(ctx, r.width()));
    JS_SetPropertyStr(ctx, obj, "height", JS_NewInt32(ctx, r.height()));
    return obj;
}

static JSValue jsNodeAddEventListener(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (!n) n = docImplFromCtx(ctx);
    if (!rt || !n || argc < 2 || !JS_IsFunction(ctx, argv[1])) return JS_UNDEFINED;
    const QString type = jsToQString(ctx, argv[0]);
    bool capture = false;
    if (argc >= 3) {
        if (JS_IsObject(argv[2])) {
            JSValue c = JS_GetPropertyStr(ctx, argv[2], "capture");
            capture = (JS_ToBool(ctx, c) != 0);
            JS_FreeValue(ctx, c);
        } else {
            capture = (JS_ToBool(ctx, argv[2]) != 0);
        }
    }
    rt->registerEventListener(ctx, n, type, argv[1], capture);
    return JS_UNDEFINED;
}

static JSValue jsNodeRemoveEventListener(JSContext *ctx, JSValueConst thisVal, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    DOM::NodeImpl *n = thisNode(ctx, thisVal);
    if (!n) n = docImplFromCtx(ctx);
    if (!rt || !n || argc < 2) return JS_UNDEFINED;
    const QString type = jsToQString(ctx, argv[0]);
    bool capture = (argc >= 3) ? (JS_ToBool(ctx, argv[2]) != 0) : false;
    rt->unregisterEventListener(ctx, n, type, argv[1], capture);
    return JS_UNDEFINED;
}

static JSValue jsNativeSetStyle(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    if (!rt || argc < 3) return JS_UNDEFINED;
    DOM::NodeImpl *n = rt->unwrapNode(argv[0]);
    if (!n || !n->isElementNode()) return JS_UNDEFINED;
    auto *el = static_cast<DOM::ElementImpl *>(n);
    auto *decl = el->getInlineStyleDecls();
    if (decl) {
        const QString prop = jsToQString(ctx, argv[1]);
        const QString val = jsToQString(ctx, argv[2]);
        if (prop == QLatin1String("cssText")) {
            decl->setCssText(DOM::DOMString(val));
        } else {
            decl->setProperty(DOM::DOMString(prop), DOM::DOMString(val), DOM::DOMString(""));
        }
        el->setChanged();
        if (auto *doc = docImplFromCtx(ctx)) doc->updateRendering();
    }
    return JS_UNDEFINED;
}

static JSValue jsNativeGetStyle(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    if (!rt || argc < 2) return qStringToJS(ctx, QString());
    DOM::NodeImpl *n = rt->unwrapNode(argv[0]);
    if (!n || !n->isElementNode()) return qStringToJS(ctx, QString());
    auto *el = static_cast<DOM::ElementImpl *>(n);
    auto *decl = el->inlineStyleDecls();
    if (!decl) return qStringToJS(ctx, QString());
    const QString prop = jsToQString(ctx, argv[1]);
    if (prop == QLatin1String("cssText")) {
        return qStringToJS(ctx, decl->cssText().string());
    }
    return qStringToJS(ctx, decl->getPropertyValue(DOM::DOMString(prop)).string());
}

static JSValue jsNativeGetComputedStyle(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    if (!rt || argc < 2) return qStringToJS(ctx, QString());
    DOM::NodeImpl *n = rt->unwrapNode(argv[0]);
    if (!n || !n->isElementNode()) return qStringToJS(ctx, QString());
    const QString prop = jsToQString(ctx, argv[1]);
    khtml::RenderStyleDeclarationImpl computed(n);
    return qStringToJS(ctx, computed.getPropertyValue(DOM::DOMString(prop)).string());
}

// ---- Document Native Methods ----

static JSValue jsDocGetElementById(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    auto *doc = docImplFromCtx(ctx);
    if (!rt || !doc || argc < 1) return JS_NULL;
    return rt->wrapNodeInContext(ctx, doc->getElementById(DOM::DOMString(jsToQString(ctx, argv[0]))));
}

static JSValue jsDocQuerySelector(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    auto *doc = docImplFromCtx(ctx);
    if (!rt || !doc || argc < 1) return JS_NULL;
    int ec = 0;
    WTF::PassRefPtr<DOM::ElementImpl> el = doc->querySelector(DOM::DOMString(jsToQString(ctx, argv[0])), ec);
    return rt->wrapNodeInContext(ctx, el.get());
}

static JSValue jsDocQuerySelectorAll(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *doc = docImplFromCtx(ctx);
    if (!doc || argc < 1) return JS_NewArray(ctx);
    int ec = 0;
    WTF::PassRefPtr<DOM::NodeListImpl> list = doc->querySelectorAll(DOM::DOMString(jsToQString(ctx, argv[0])), ec);
    return nodeListToJSArray(ctx, list.get());
}

static JSValue jsDocGetElementsByTagName(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *doc = docImplFromCtx(ctx);
    if (!doc || argc < 1) return JS_NewArray(ctx);
    WTF::PassRefPtr<DOM::NodeListImpl> list = doc->getElementsByTagName(DOM::DOMString(jsToQString(ctx, argv[0])));
    return nodeListToJSArray(ctx, list.get());
}

static JSValue jsDocGetElementsByClassName(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *doc = docImplFromCtx(ctx);
    if (!doc || argc < 1) return JS_NewArray(ctx);
    WTF::PassRefPtr<DOM::NodeListImpl> list = doc->getElementsByClassName(DOM::DOMString(jsToQString(ctx, argv[0])));
    return nodeListToJSArray(ctx, list.get());
}

static JSValue jsDocCreateElement(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    auto *doc = docImplFromCtx(ctx);
    if (!rt || !doc || argc < 1) return JS_NULL;
    int ec = 0;
    DOM::ElementImpl *el = doc->createElement(DOM::DOMString(jsToQString(ctx, argv[0])), &ec);
    return rt->wrapNodeInContext(ctx, el);
}

static JSValue jsDocCreateElementNS(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    auto *doc = docImplFromCtx(ctx);
    if (!rt || !doc || argc < 2) return JS_NULL;
    int ec = 0;
    DOM::ElementImpl *el = doc->createElementNS(DOM::DOMString(jsToQString(ctx, argv[0])),
                                                DOM::DOMString(jsToQString(ctx, argv[1])), &ec);
    return rt->wrapNodeInContext(ctx, el);
}

static JSValue jsDocCreateTextNode(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *rt = rtFromCtx(ctx);
    auto *doc = docImplFromCtx(ctx);
    if (!rt || !doc) return JS_NULL;
    QString text = argc >= 1 ? jsToQString(ctx, argv[0]) : QString();
    return rt->wrapNodeInContext(ctx, doc->createTextNode(DOM::DOMString(text)));
}

static JSValue jsDocCreateFragment(JSContext *ctx, JSValueConst, int, JSValueConst *) {
    auto *rt = rtFromCtx(ctx);
    auto *doc = docImplFromCtx(ctx);
    if (!rt || !doc) return JS_NULL;
    return rt->wrapNodeInContext(ctx, doc->createDocumentFragment());
}

static JSValue jsDocWrite(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    auto *doc = docImplFromCtx(ctx);
    if (!doc) return JS_UNDEFINED;
    QString out;
    for (int i = 0; i < argc; ++i) out += jsToQString(ctx, argv[i]);
    doc->write(out);
    return JS_UNDEFINED;
}

static JSValue jsDocGetProp(JSContext *ctx, JSValueConst, int magic) {
    auto *rt = rtFromCtx(ctx);
    auto *doc = docImplFromCtx(ctx);
    if (!rt || !doc) return JS_NULL;
    switch (magic) {
    case 0: return rt->wrapNodeInContext(ctx, doc->body());
    case 1: {
        WTF::PassRefPtr<DOM::NodeListImpl> heads = doc->getElementsByTagName(DOM::DOMString("head"));
        return (heads && heads->length() > 0) ? rt->wrapNodeInContext(ctx, heads->item(0)) : JS_NULL;
    }
    case 2: return rt->wrapNodeInContext(ctx, doc->documentElement());
    case 3: return qStringToJS(ctx, doc->title().string());
    case 4: return qStringToJS(ctx, rt->part() ? rt->part()->url().toString() : QString());
    case 5: return qStringToJS(ctx, doc->parsing() ? QStringLiteral("interactive") : QStringLiteral("complete"));
    case 6: return rt->wrapNodeInContext(ctx, doc->focusNode());
    case 7: { // cookie
        if (auto *hdoc = htmlDocFromCtx(ctx)) {
            return qStringToJS(ctx, hdoc->cookie().string());
        }
        return qStringToJS(ctx, QString());
    }
    case 8: return qStringToJS(ctx, rt->part() ? rt->part()->url().host() : QString());
    case 9: return JS_GetGlobalObject(ctx); // defaultView
    case 10: { // currentScript
        const QString curUrl = rt->currentScriptUrl();
        WTF::PassRefPtr<DOM::NodeListImpl> scripts = doc->getElementsByTagName(DOM::DOMString("script"));
        if (scripts && scripts->length() > 0) {
            // Try matching by src first; otherwise return last <script> element
            for (int i = static_cast<int>(scripts->length()) - 1; i >= 0; --i) {
                DOM::NodeImpl *n = scripts->item(i);
                if (n && n->isElementNode()) {
                    const QString srcAttr = static_cast<DOM::ElementImpl *>(n)->getAttribute(ATTR_SRC).string();
                    if (!curUrl.isEmpty() && !srcAttr.isEmpty() &&
                        (curUrl == srcAttr || curUrl.endsWith(srcAttr) || doc->completeURL(srcAttr) == curUrl)) {
                        return rt->wrapNodeInContext(ctx, n);
                    }
                }
            }
            if (curUrl.isEmpty() || curUrl == (rt->part() ? rt->part()->url().toString() : QString())) {
                return rt->wrapNodeInContext(ctx, scripts->item(scripts->length() - 1));
            }
        }
        JSValue stub = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, stub, "src", qStringToJS(ctx, curUrl));
        JS_SetPropertyStr(ctx, stub, "tagName", qStringToJS(ctx, QStringLiteral("SCRIPT")));
        return stub;
    }
    case 11: { WTF::PassRefPtr<DOM::NodeListImpl> l = doc->getElementsByTagName(DOM::DOMString("script")); return nodeListToJSArray(ctx, l.get()); }
    case 12: { WTF::PassRefPtr<DOM::NodeListImpl> l = doc->getElementsByTagName(DOM::DOMString("form")); return nodeListToJSArray(ctx, l.get()); }
    case 13: { WTF::PassRefPtr<DOM::NodeListImpl> l = doc->getElementsByTagName(DOM::DOMString("img")); return nodeListToJSArray(ctx, l.get()); }
    case 14: { WTF::PassRefPtr<DOM::NodeListImpl> l = doc->getElementsByTagName(DOM::DOMString("a")); return nodeListToJSArray(ctx, l.get()); }
    case 15: {
        JSValue global = JS_GetGlobalObject(ctx);
        JSValue loc = JS_GetPropertyStr(ctx, global, "location");
        JS_FreeValue(ctx, global);
        return loc;
    }
    case 16: return qStringToJS(ctx, QStringLiteral("CSS1Compat"));
    case 17: return qStringToJS(ctx, QStringLiteral("visible"));
    case 18: return JS_FALSE;
    case 19: return qStringToJS(ctx, QStringLiteral("UTF-8"));
    case 20: return JS_NewArray(ctx); // styleSheets
    default: return JS_UNDEFINED;
    }
}

static JSValue jsDocSetProp(JSContext *ctx, JSValueConst, JSValueConst val, int magic) {
    auto *doc = docImplFromCtx(ctx);
    if (!doc) return JS_UNDEFINED;
    switch (magic) {
    case 3: // title
        doc->setTitle(DOM::DOMString(jsToQString(ctx, val)));
        break;
    case 7: // cookie
        if (auto *hdoc = htmlDocFromCtx(ctx)) {
            hdoc->setCookie(DOM::DOMString(jsToQString(ctx, val)));
        }
        break;
    default:
        break;
    }
    return JS_UNDEFINED;
}

static const JSCFunctionListEntry g_nodeProtoFuncs[] = {
    JS_CGETSET_MAGIC_DEF("nodeType", jsNodeGetProp, nullptr, 0),
    JS_CGETSET_MAGIC_DEF("nodeName", jsNodeGetProp, nullptr, 1),
    JS_CGETSET_MAGIC_DEF("tagName", jsNodeGetProp, nullptr, 2),
    JS_CGETSET_MAGIC_DEF("textContent", jsNodeGetProp, jsNodeSetProp, 3),
    JS_CGETSET_MAGIC_DEF("innerHTML", jsNodeGetProp, jsNodeSetProp, 4),
    JS_CGETSET_MAGIC_DEF("innerText", jsNodeGetProp, jsNodeSetProp, 5),
    JS_CGETSET_MAGIC_DEF("parentNode", jsNodeGetProp, nullptr, 6),
    JS_CGETSET_MAGIC_DEF("parentElement", jsNodeGetProp, nullptr, 7),
    JS_CGETSET_MAGIC_DEF("firstChild", jsNodeGetProp, nullptr, 8),
    JS_CGETSET_MAGIC_DEF("lastChild", jsNodeGetProp, nullptr, 9),
    JS_CGETSET_MAGIC_DEF("nextSibling", jsNodeGetProp, nullptr, 10),
    JS_CGETSET_MAGIC_DEF("previousSibling", jsNodeGetProp, nullptr, 11),
    JS_CGETSET_MAGIC_DEF("childNodes", jsNodeGetProp, nullptr, 12),
    JS_CGETSET_MAGIC_DEF("children", jsNodeGetProp, nullptr, 13),
    JS_CGETSET_MAGIC_DEF("id", jsNodeGetProp, jsNodeSetProp, 14),
    JS_CGETSET_MAGIC_DEF("className", jsNodeGetProp, jsNodeSetProp, 15),
    JS_CGETSET_MAGIC_DEF("value", jsNodeGetProp, jsNodeSetProp, 16),
    JS_CGETSET_MAGIC_DEF("checked", jsNodeGetProp, jsNodeSetProp, 17),
    JS_CGETSET_MAGIC_DEF("disabled", jsNodeGetProp, jsNodeSetProp, 18),
    JS_CGETSET_MAGIC_DEF("href", jsNodeGetProp, jsNodeSetProp, 19),
    JS_CGETSET_MAGIC_DEF("src", jsNodeGetProp, jsNodeSetProp, 20),
    JS_CGETSET_MAGIC_DEF("nodeValue", jsNodeGetProp, jsNodeSetProp, 21),
    JS_CGETSET_MAGIC_DEF("offsetWidth", jsNodeGetProp, nullptr, 22),
    JS_CGETSET_MAGIC_DEF("offsetHeight", jsNodeGetProp, nullptr, 23),
    JS_CGETSET_MAGIC_DEF("clientWidth", jsNodeGetProp, nullptr, 22),
    JS_CGETSET_MAGIC_DEF("clientHeight", jsNodeGetProp, nullptr, 23),
    JS_CGETSET_MAGIC_DEF("firstElementChild", jsNodeGetProp, nullptr, 24),
    JS_CGETSET_MAGIC_DEF("nextElementSibling", jsNodeGetProp, nullptr, 25),
    JS_CGETSET_MAGIC_DEF("previousElementSibling", jsNodeGetProp, nullptr, 26),
    JS_CGETSET_MAGIC_DEF("lastElementChild", jsNodeGetProp, nullptr, 27),
    JS_CGETSET_MAGIC_DEF("type", jsNodeGetProp, jsNodeSetProp, 28),
    JS_CGETSET_MAGIC_DEF("name", jsNodeGetProp, jsNodeSetProp, 29),
    JS_CFUNC_DEF("getAttribute", 1, jsNodeGetAttribute),
    JS_CFUNC_DEF("setAttribute", 2, jsNodeSetAttribute),
    JS_CFUNC_DEF("removeAttribute", 1, jsNodeRemoveAttribute),
    JS_CFUNC_DEF("hasAttribute", 1, jsNodeHasAttribute),
    JS_CFUNC_DEF("appendChild", 1, jsNodeAppendChild),
    JS_CFUNC_DEF("insertBefore", 2, jsNodeInsertBefore),
    JS_CFUNC_DEF("removeChild", 1, jsNodeRemoveChild),
    JS_CFUNC_DEF("remove", 0, jsNodeRemove),
    JS_CFUNC_DEF("cloneNode", 1, jsNodeCloneNode),
    JS_CFUNC_DEF("contains", 1, jsNodeContains),
    JS_CFUNC_DEF("querySelector", 1, jsNodeQuerySelector),
    JS_CFUNC_DEF("querySelectorAll", 1, jsNodeQuerySelectorAll),
    JS_CFUNC_DEF("getElementsByTagName", 1, jsNodeGetElementsByTagName),
    JS_CFUNC_DEF("getElementsByClassName", 1, jsNodeGetElementsByClassName),
    JS_CFUNC_DEF("focus", 0, jsNodeFocus),
    JS_CFUNC_DEF("blur", 0, jsNodeBlur),
    JS_CFUNC_DEF("click", 0, jsNodeClick),
    JS_CFUNC_DEF("submit", 0, jsNodeSubmit),
    JS_CFUNC_DEF("getBoundingClientRect", 0, jsNodeGetBoundingClientRect),
    JS_CFUNC_DEF("addEventListener", 3, jsNodeAddEventListener),
    JS_CFUNC_DEF("removeEventListener", 3, jsNodeRemoveEventListener),
};

static const JSCFunctionListEntry g_documentFuncs[] = {
    JS_CGETSET_MAGIC_DEF("body", jsDocGetProp, nullptr, 0),
    JS_CGETSET_MAGIC_DEF("head", jsDocGetProp, nullptr, 1),
    JS_CGETSET_MAGIC_DEF("documentElement", jsDocGetProp, nullptr, 2),
    JS_CGETSET_MAGIC_DEF("title", jsDocGetProp, jsDocSetProp, 3),
    JS_CGETSET_MAGIC_DEF("URL", jsDocGetProp, nullptr, 4),
    JS_CGETSET_MAGIC_DEF("documentURI", jsDocGetProp, nullptr, 4),
    JS_CGETSET_MAGIC_DEF("readyState", jsDocGetProp, nullptr, 5),
    JS_CGETSET_MAGIC_DEF("activeElement", jsDocGetProp, nullptr, 6),
    JS_CGETSET_MAGIC_DEF("cookie", jsDocGetProp, jsDocSetProp, 7),
    JS_CGETSET_MAGIC_DEF("domain", jsDocGetProp, nullptr, 8),
    JS_CGETSET_MAGIC_DEF("defaultView", jsDocGetProp, nullptr, 9),
    JS_CGETSET_MAGIC_DEF("currentScript", jsDocGetProp, nullptr, 10),
    JS_CGETSET_MAGIC_DEF("scripts", jsDocGetProp, nullptr, 11),
    JS_CGETSET_MAGIC_DEF("forms", jsDocGetProp, nullptr, 12),
    JS_CGETSET_MAGIC_DEF("images", jsDocGetProp, nullptr, 13),
    JS_CGETSET_MAGIC_DEF("links", jsDocGetProp, nullptr, 14),
    JS_CGETSET_MAGIC_DEF("location", jsDocGetProp, nullptr, 15),
    JS_CGETSET_MAGIC_DEF("compatMode", jsDocGetProp, nullptr, 16),
    JS_CGETSET_MAGIC_DEF("visibilityState", jsDocGetProp, nullptr, 17),
    JS_CGETSET_MAGIC_DEF("hidden", jsDocGetProp, nullptr, 18),
    JS_CGETSET_MAGIC_DEF("characterSet", jsDocGetProp, nullptr, 19),
    JS_CGETSET_MAGIC_DEF("charset", jsDocGetProp, nullptr, 19),
    JS_CGETSET_MAGIC_DEF("styleSheets", jsDocGetProp, nullptr, 20),
    JS_CFUNC_DEF("getElementById", 1, jsDocGetElementById),
    JS_CFUNC_DEF("querySelector", 1, jsDocQuerySelector),
    JS_CFUNC_DEF("querySelectorAll", 1, jsDocQuerySelectorAll),
    JS_CFUNC_DEF("getElementsByTagName", 1, jsDocGetElementsByTagName),
    JS_CFUNC_DEF("getElementsByClassName", 1, jsDocGetElementsByClassName),
    JS_CFUNC_DEF("createElement", 1, jsDocCreateElement),
    JS_CFUNC_DEF("createElementNS", 2, jsDocCreateElementNS),
    JS_CFUNC_DEF("createTextNode", 1, jsDocCreateTextNode),
    JS_CFUNC_DEF("createDocumentFragment", 0, jsDocCreateFragment),
    JS_CFUNC_DEF("write", 1, jsDocWrite),
    JS_CFUNC_DEF("writeln", 1, jsDocWrite),
    JS_CFUNC_DEF("addEventListener", 3, jsNodeAddEventListener),
    JS_CFUNC_DEF("removeEventListener", 3, jsNodeRemoveEventListener),
};

// ---- ES2023+ Web Standard Bootstrap (runs inside QuickJS-ng) ----

static const char *kWebBootstrapJS = R"JS(
(function(global) {
    // 1. style & dataset & classList & modern Node helpers on __NexusNodeProto
    const proto = global.__NexusNodeProto;
    if (proto) {
        const camelToKebab = (s) => String(s).replace(/([A-Z])/g, '-$1').toLowerCase();

        Object.defineProperty(proto, 'style', {
            configurable: true,
            get() {
                const node = this;
                return new Proxy({}, {
                    get(_, prop) {
                        if (prop === 'setProperty') return (p, v) => global.__nnSetStyle(node, p, v ?? '');
                        if (prop === 'getPropertyValue') return (p) => global.__nnGetStyle(node, p);
                        if (prop === 'removeProperty') return (p) => global.__nnSetStyle(node, p, '');
                        if (typeof prop === 'symbol') return undefined;
                        return global.__nnGetStyle(node, prop === 'cssText' ? 'cssText' : camelToKebab(prop));
                    },
                    set(_, prop, value) {
                        if (typeof prop === 'symbol') return true;
                        global.__nnSetStyle(node, prop === 'cssText' ? 'cssText' : camelToKebab(prop), String(value ?? ''));
                        return true;
                    }
                });
            }
        });

        Object.defineProperty(proto, 'dataset', {
            configurable: true,
            get() {
                const node = this;
                return new Proxy({}, {
                    get(_, prop) {
                        if (typeof prop === 'symbol') return undefined;
                        const val = node.getAttribute('data-' + camelToKebab(prop));
                        return val === null ? undefined : val;
                    },
                    set(_, prop, value) {
                        if (typeof prop === 'symbol') return true;
                        node.setAttribute('data-' + camelToKebab(prop), String(value));
                        return true;
                    },
                    deleteProperty(_, prop) {
                        if (typeof prop !== 'symbol') node.removeAttribute('data-' + camelToKebab(prop));
                        return true;
                    }
                });
            }
        });

        Object.defineProperty(proto, 'classList', {
            configurable: true,
            get() {
                const node = this;
                const getList = () => (node.className || '').trim().split(/\s+/).filter(Boolean);
                const setList = (arr) => { node.className = arr.join(' '); };
                return {
                    get length() { return getList().length; },
                    item(i) { return getList()[i] ?? null; },
                    contains(c) { return getList().includes(c); },
                    add(...cls) {
                        const list = getList();
                        for (const c of cls) if (c && !list.includes(c)) list.push(c);
                        setList(list);
                    },
                    remove(...cls) {
                        setList(getList().filter(c => !cls.includes(c)));
                    },
                    toggle(c, force) {
                        const has = getList().includes(c);
                        const shouldAdd = force !== undefined ? Boolean(force) : !has;
                        if (shouldAdd && !has) this.add(c);
                        else if (!shouldAdd && has) this.remove(c);
                        return shouldAdd;
                    },
                    replace(oldC, newC) {
                        const list = getList();
                        const idx = list.indexOf(oldC);
                        if (idx < 0) return false;
                        list[idx] = newC;
                        setList(list);
                        return true;
                    },
                    toString() { return node.className || ''; }
                };
            }
        });

        proto.append = function(...items) {
            for (const it of items) {
                this.appendChild(typeof it === 'string' ? document.createTextNode(it) : it);
            }
        };
        proto.prepend = function(...items) {
            const first = this.firstChild;
            for (const it of items) {
                this.insertBefore(typeof it === 'string' ? document.createTextNode(it) : it, first);
            }
        };
        proto.matches = function(sel) {
            const list = document.querySelectorAll(sel);
            return list.includes(this);
        };
        proto.closest = function(sel) {
            let cur = this;
            while (cur && cur.nodeType === 1) {
                if (cur.matches(sel)) return cur;
                cur = cur.parentElement;
            }
            return null;
        };
        proto.dispatchEvent = function(ev) {
            return true;
        };
        proto.getContext = function(type) {
            if (String(type).toLowerCase() === '2d') {
                return {
                    canvas: this,
                    fillStyle: '#000000', strokeStyle: '#000000', lineWidth: 1, font: '10px sans-serif',
                    save() {}, restore() {}, scale() {}, rotate() {}, translate() {}, transform() {}, setTransform() {},
                    clearRect() {}, fillRect() {}, strokeRect() {}, beginPath() {}, closePath() {},
                    moveTo() {}, lineTo() {}, arc() {}, rect() {}, fill() {}, stroke() {}, clip() {},
                    fillText() {}, strokeText() {}, measureText(t) { return { width: String(t || '').length * 7 }; },
                    drawImage() {}, createImageData(w, h) { return { width: w, height: h, data: new Uint8ClampedArray(w * h * 4) }; },
                    getImageData(x, y, w, h) { return { width: w, height: h, data: new Uint8ClampedArray(w * h * 4) }; },
                    putImageData() {}
                };
            }
            return null;
        };
        proto.toDataURL = function() { return 'data:image/png;base64,'; };
    }

    // 2. Modern URLSearchParams & URL
    class URLSearchParams {
        constructor(init = '') {
            this._entries = [];
            if (typeof init === 'string') {
                const s = init.startsWith('?') ? init.slice(1) : init;
                if (s) {
                    for (const part of s.split('&')) {
                        const idx = part.indexOf('=');
                        const k = decodeURIComponent((idx >= 0 ? part.slice(0, idx) : part).replace(/\+/g, ' '));
                        const v = decodeURIComponent((idx >= 0 ? part.slice(idx + 1) : '').replace(/\+/g, ' '));
                        this._entries.push([k, v]);
                    }
                }
            } else if (init && typeof init === 'object') {
                for (const [k, v] of Object.entries(init)) this._entries.push([String(k), String(v)]);
            }
        }
        append(k, v) { this._entries.push([String(k), String(v)]); }
        set(k, v) {
            this.delete(k);
            this.append(k, v);
        }
        get(k) { const f = this._entries.find(e => e[0] === k); return f ? f[1] : null; }
        getAll(k) { return this._entries.filter(e => e[0] === k).map(e => e[1]); }
        has(k) { return this._entries.some(e => e[0] === k); }
        delete(k) { this._entries = this._entries.filter(e => e[0] !== k); }
        entries() { return this._entries[Symbol.iterator](); }
        keys() { return this._entries.map(e => e[0])[Symbol.iterator](); }
        values() { return this._entries.map(e => e[1])[Symbol.iterator](); }
        forEach(fn, thisArg) { for (const [k, v] of this._entries) fn.call(thisArg, v, k, this); }
        [Symbol.iterator]() { return this.entries(); }
        toString() {
            return this._entries.map(([k, v]) => encodeURIComponent(k) + '=' + encodeURIComponent(v)).join('&');
        }
    }
    global.URLSearchParams = URLSearchParams;

    class URL {
        constructor(url, base) {
            let full = String(url);
            if (base && !/^[a-zA-Z][a-zA-Z0-9+.-]*:/.test(full)) {
                const b = new URL(String(base));
                if (full.startsWith('//')) full = b.protocol + full;
                else if (full.startsWith('/')) full = b.origin + full;
                else full = b.origin + b.pathname.replace(/[^/]*$/, '') + full;
            }
            const m = full.match(/^([a-zA-Z][a-zA-Z0-9+.-]*:)\/\/([^/?#]*)([^?#]*)(\?[^#]*)?(#.*)?$/);
            if (!m) {
                this.protocol = 'about:'; this.host = ''; this.hostname = ''; this.port = '';
                this.pathname = full; this.search = ''; this.hash = '';
            } else {
                this.protocol = m[1].toLowerCase();
                this.host = m[2] || '';
                const hp = this.host.split(':');
                this.hostname = hp[0] || '';
                this.port = hp[1] || '';
                this.pathname = m[3] || '/';
                this.search = m[4] || '';
                this.hash = m[5] || '';
            }
            this.searchParams = new URLSearchParams(this.search);
        }
        get origin() { return this.host ? (this.protocol + '//' + this.host) : 'null'; }
        get href() {
            const qs = this.searchParams.toString();
            const s = qs ? ('?' + qs) : this.search;
            return this.host ? `${this.protocol}//${this.host}${this.pathname}${s}${this.hash}` : this.pathname;
        }
        toString() { return this.href; }
    }
    global.URL = URL;

    // 3. TextEncoder / TextDecoder
    global.TextEncoder = class TextEncoder {
        constructor() { this.encoding = 'utf-8'; }
        encode(str = '') {
            const s = unescape(encodeURIComponent(String(str)));
            const out = new Uint8Array(s.length);
            for (let i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
            return out;
        }
    };
    global.TextDecoder = class TextDecoder {
        constructor(enc = 'utf-8') { this.encoding = enc; }
        decode(buf) {
            if (!buf) return '';
            const bytes = buf instanceof Uint8Array ? buf : new Uint8Array(buf.buffer || buf);
            let bin = '';
            for (let i = 0; i < bytes.length; i++) bin += String.fromCharCode(bytes[i]);
            try { return decodeURIComponent(escape(bin)); } catch { return bin; }
        }
    };

    // 4. Headers, Response, fetch(), XMLHttpRequest
    class Headers {
        constructor(init) {
            this._map = new Map();
            if (init && typeof init === 'object') {
                const entries = init instanceof Headers ? init.entries() : Object.entries(init);
                for (const [k, v] of entries) this.set(k, v);
            }
        }
        set(k, v) { this._map.set(String(k).toLowerCase(), String(v)); }
        get(k) { return this._map.get(String(k).toLowerCase()) ?? null; }
        has(k) { return this._map.has(String(k).toLowerCase()); }
        delete(k) { this._map.delete(String(k).toLowerCase()); }
        entries() { return this._map.entries(); }
        forEach(fn) { this._map.forEach((v, k) => fn(v, k, this)); }
        [Symbol.iterator]() { return this._map.entries(); }
    }
    global.Headers = Headers;

    class Response {
        constructor(body, init = {}) {
            this._body = body ?? '';
            this.status = init.status ?? 200;
            this.statusText = init.statusText ?? '';
            this.ok = this.status >= 200 && this.status < 300;
            this.url = init.url ?? '';
            this.headers = new Headers(init.headers);
        }
        async text() { return String(this._body); }
        async json() { return JSON.parse(String(this._body)); }
        async arrayBuffer() { return new TextEncoder().encode(String(this._body)).buffer; }
    }
    global.Response = Response;

    global.fetch = function(input, init = {}) {
        const url = typeof input === 'string' ? input : String(input?.url ?? input);
        const method = String(init.method || 'GET').toUpperCase();
        const credentials = String(init.credentials || 'same-origin').toLowerCase();
        const hdrs = {};
        if (init.headers) {
            const h = new Headers(init.headers);
            h.forEach((v, k) => { hdrs[k] = v; });
        }
        const body = init.body !== undefined && init.body !== null ? String(init.body) : null;
        return new Promise((resolve, reject) => {
            global.__nnFetch(url, method, JSON.stringify(hdrs), body, (resObj) => {
                resolve(new Response(resObj.body, {
                    status: resObj.status,
                    statusText: resObj.statusText,
                    url: resObj.url,
                    headers: resObj.headers
                }));
            }, (errMsg) => {
                reject(new TypeError(errMsg || 'Network request failed'));
            }, credentials);
        });
    };

    global.XMLHttpRequest = class XMLHttpRequest {
        constructor() {
            this.readyState = 0; this.status = 0; this.statusText = '';
            this.responseText = ''; this.response = '';
            this.withCredentials = false;
            this._headers = {}; this._respHeaders = new Headers(); this._listeners = {};
        }
        open(method, url) { this._method = method || 'GET'; this._url = url; this.readyState = 1; }
        setRequestHeader(k, v) { this._headers[k] = v; }
        getResponseHeader(name) { return this._respHeaders.get(name); }
        getAllResponseHeaders() {
            let out = '';
            this._respHeaders.forEach((v, k) => { out += `${k}: ${v}\r\n`; });
            return out;
        }
        addEventListener(type, fn) { (this._listeners[type] ||= []).push(fn); }
        send(body = null) {
            const credentials = this.withCredentials ? 'include' : 'same-origin';
            global.fetch(this._url, { method: this._method, headers: this._headers, body, credentials }).then(async (res) => {
                this.status = res.status; this.statusText = res.statusText;
                this._respHeaders = res.headers;
                this.responseText = await res.text(); this.response = this.responseText;
                this.readyState = 4;
                if (typeof this.onreadystatechange === 'function') this.onreadystatechange();
                if (typeof this.onload === 'function') this.onload();
                for (const fn of (this._listeners.load || [])) fn({ target: this });
            }).catch((e) => {
                this.readyState = 4;
                if (typeof this.onerror === 'function') this.onerror(e);
                for (const fn of (this._listeners.error || [])) fn(e);
            });
        }
    };

    // 5. Location, History, Navigator, Screen, Storage, Observers, Events
    const parseLoc = () => new URL(global.__nnGetHref());
    global.location = {
        get href() { return global.__nnGetHref(); },
        set href(v) { global.__nnNavigate(String(v)); },
        get protocol() { return parseLoc().protocol; },
        get host() { return parseLoc().host; },
        get hostname() { return parseLoc().hostname; },
        get port() { return parseLoc().port; },
        get pathname() { return parseLoc().pathname; },
        get search() { return parseLoc().search; },
        get hash() { return parseLoc().hash; },
        get origin() { return parseLoc().origin; },
        assign(v) { global.__nnNavigate(String(v)); },
        replace(v) { global.__nnNavigate(String(v)); },
        reload() { global.__nnNavigate(global.__nnGetHref()); },
        toString() { return global.__nnGetHref(); }
    };
    if (global.document) {
        Object.defineProperty(global.document, 'location', {
            get() { return global.location; },
            set(v) { global.location.href = v; }
        });
        global.document.defaultView = global;
    }

    global.history = {
        length: 1, state: null,
        back() {}, forward() {}, go() {},
        pushState(s) { this.state = s; },
        replaceState(s) { this.state = s; }
    };

    global.navigator = {
        userAgent: 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Hooda/0.3',
        appName: 'Hooda',
        appVersion: '0.3.0',
        platform: 'Win32',
        vendor: 'Hooda',
        language: 'en-US',
        languages: ['en-US', 'en'],
        cookieEnabled: true,
        onLine: true,
        hardwareConcurrency: 8
    };

    global.screen = { width: 1440, height: 900, availWidth: 1440, availHeight: 875, colorDepth: 24, pixelDepth: 24 };

    global.localStorage = {
        getItem: (k) => global.__nnLocalGet(String(k)),
        setItem: (k, v) => global.__nnLocalSet(String(k), String(v)),
        removeItem: (k) => global.__nnLocalRemove(String(k)),
        clear: () => global.__nnLocalClear()
    };

    const _sess = new Map();
    global.sessionStorage = {
        get length() { return _sess.size; },
        getItem: (k) => _sess.has(String(k)) ? _sess.get(String(k)) : null,
        setItem: (k, v) => { _sess.set(String(k), String(v)); },
        removeItem: (k) => { _sess.delete(String(k)); },
        clear: () => { _sess.clear(); },
        key: (i) => Array.from(_sess.keys())[i] ?? null
    };

    global.queueMicrotask = (fn) => Promise.resolve().then(fn);
    global.requestAnimationFrame = (fn) => setTimeout(() => fn(performance.now()), 16);
    global.cancelAnimationFrame = (id) => clearTimeout(id);
    global.getComputedStyle = (el) => {
        if (!el) return { getPropertyValue: () => '' };
        const camelToKebab = (s) => String(s).replace(/([A-Z])/g, '-$1').toLowerCase();
        return new Proxy({}, {
            get(_, prop) {
                if (prop === 'getPropertyValue') return (p) => global.__nnGetComputedStyle(el, String(p));
                if (typeof prop === 'symbol') return undefined;
                return global.__nnGetComputedStyle(el, prop.startsWith('--') ? prop : camelToKebab(prop));
            }
        });
    };
    global.matchMedia = (q) => ({
        matches: false, media: String(q),
        addListener() {}, removeListener() {},
        addEventListener() {}, removeEventListener() {}
    });
    global.structuredClone = (v) => JSON.parse(JSON.stringify(v));

    global.crypto = {
        getRandomValues: (arr) => global.__nnCryptoRandomBytes(arr),
        randomUUID: () => {
            const b = new Uint8Array(16);
            global.__nnCryptoRandomBytes(b);
            b[6] = (b[6] & 0x0f) | 0x40;
            b[8] = (b[8] & 0x3f) | 0x80;
            const hex = Array.from(b, x => x.toString(16).padStart(2, '0')).join('');
            return `${hex.slice(0,8)}-${hex.slice(8,12)}-${hex.slice(12,16)}-${hex.slice(16,20)}-${hex.slice(20)}`;
        }
    };

    class Event {
        constructor(type, opts = {}) {
            this.type = String(type);
            this.bubbles = Boolean(opts.bubbles);
            this.cancelable = Boolean(opts.cancelable);
            this.defaultPrevented = false;
            this.target = null;
            this.currentTarget = null;
        }
        preventDefault() { this.defaultPrevented = true; }
        stopPropagation() {}
        stopImmediatePropagation() {}
    }
    class CustomEvent extends Event {
        constructor(type, opts = {}) { super(type, opts); this.detail = opts.detail ?? null; }
    }
    global.Event = Event;
    global.CustomEvent = CustomEvent;
    global.MouseEvent = Event;
    global.KeyboardEvent = Event;
    global.InputEvent = Event;

    class NoopObserver {
        constructor(cb) { this._cb = cb; }
        observe() {}
        unobserve() {}
        disconnect() {}
        takeRecords() { return []; }
    }
    global.MutationObserver = NoopObserver;
    global.ResizeObserver = NoopObserver;
    global.IntersectionObserver = NoopObserver;
    global.AbortController = class AbortController {
        constructor() { this.signal = { aborted: false, addEventListener() {}, removeEventListener() {} }; }
        abort() { this.signal.aborted = true; }
    };

    global.Node = { ELEMENT_NODE: 1, TEXT_NODE: 3, COMMENT_NODE: 8, DOCUMENT_NODE: 9, DOCUMENT_FRAGMENT_NODE: 11 };
    global.HTMLElement = function HTMLElement() {};
    global.Element = function Element() {};
    global.window = global;
    global.self = global;
    global.top = global;
    global.parent = global;
    global.frames = global;
    global.devicePixelRatio = 2;
})(globalThis);
)JS";

// ---- Scoped Extension API Bootstrap (NEVER exposed on normal web pages) ----
// Receives (extId, nativeBridge, allowTabs) as arguments so no __nnExt* globals exist anywhere.
static const char *kExtensionApiBootstrapJS = R"JS(
(function(extId, bridge, allowTabs) {
    const _extListeners = [];
    const makeStorageArea = () => ({
        get(keys, cb) {
            let reqKeys = [];
            let defaults = null;
            if (typeof keys === 'function') {
                cb = keys;
            } else if (typeof keys === 'string') {
                reqKeys = [keys];
            } else if (Array.isArray(keys)) {
                reqKeys = keys.map(String);
            } else if (keys && typeof keys === 'object') {
                defaults = keys;
                reqKeys = Object.keys(keys);
            }
            let result = {};
            try {
                result = JSON.parse(bridge.storageGet(JSON.stringify(reqKeys)) || '{}');
            } catch {}
            if (defaults) {
                result = Object.assign({}, defaults, result);
            }
            if (typeof cb === 'function') {
                cb(result);
                return;
            }
            return Promise.resolve(result);
        },
        set(items, cb) {
            try {
                bridge.storageSet(JSON.stringify(items || {}));
            } catch {}
            if (typeof cb === 'function') {
                cb();
                return;
            }
            return Promise.resolve();
        },
        remove(keys, cb) {
            const list = Array.isArray(keys) ? keys.map(String) : [String(keys)];
            bridge.storageRemove(JSON.stringify(list));
            if (typeof cb === 'function') {
                cb();
                return;
            }
            return Promise.resolve();
        },
        clear(cb) {
            bridge.storageClear();
            if (typeof cb === 'function') {
                cb();
                return;
            }
            return Promise.resolve();
        }
    });

    const actionStub = {
        setBadgeText() { return Promise.resolve(); },
        setBadgeBackgroundColor() { return Promise.resolve(); },
        setTitle() { return Promise.resolve(); },
        setIcon() { return Promise.resolve(); },
        onClicked: { addListener() {}, removeListener() {} }
    };

    const api = {
        runtime: {
            id: extId,
            lastError: null,
            getManifest() {
                try { return JSON.parse(bridge.getManifest() || '{}'); } catch { return {}; }
            },
            getURL(relPath) {
                return bridge.getURL(String(relPath || ''));
            },
            sendMessage(msg, cb) {
                let replyVal = undefined;
                const sendResponse = (resp) => { replyVal = resp; };
                for (const fn of _extListeners) {
                    try {
                        const r = fn(msg, { id: extId, url: globalThis.__nnGetHref() }, sendResponse);
                        if (r !== undefined && replyVal === undefined) replyVal = r;
                    } catch (e) { console.error(e); }
                }
                if (typeof cb === 'function') {
                    cb(replyVal);
                    return;
                }
                return Promise.resolve(replyVal);
            },
            onMessage: {
                addListener(fn) { if (typeof fn === 'function') _extListeners.push(fn); },
                removeListener(fn) {
                    const idx = _extListeners.indexOf(fn);
                    if (idx >= 0) _extListeners.splice(idx, 1);
                },
                hasListener(fn) { return _extListeners.includes(fn); }
            }
        },
        storage: {
            local: makeStorageArea(),
            sync: makeStorageArea(),
            session: makeStorageArea(),
            onChanged: { addListener() {}, removeListener() {} }
        },
        i18n: {
            getMessage(name) { return bridge.getI18n(String(name || '')); },
            getUILanguage() { return 'en-US'; }
        },
        action: actionStub,
        browserAction: actionStub,
        permissions: {
            contains(query, cb) {
                let ok = true;
                if (query && Array.isArray(query.permissions)) {
                    for (const p of query.permissions) {
                        if (!bridge.hasPermission(String(p))) { ok = false; break; }
                    }
                }
                if (typeof cb === 'function') { cb(ok); return; }
                return Promise.resolve(ok);
            }
        }
    };

    if (allowTabs) {
        api.tabs = {
            query(queryInfo, cb) {
                let tabs = [];
                try { tabs = JSON.parse(bridge.tabsQuery() || '[]'); } catch {}
                if (queryInfo && typeof queryInfo === 'object') {
                    if (queryInfo.active === true) tabs = tabs.filter(t => t.active);
                }
                if (typeof cb === 'function') {
                    cb(tabs);
                    return;
                }
                return Promise.resolve(tabs);
            },
            create(createProps, cb) {
                const url = createProps && createProps.url ? String(createProps.url) : 'about:hooda';
                bridge.tabsCreate(url);
                const tabObj = { id: Date.now(), url, active: true };
                if (typeof cb === 'function') {
                    cb(tabObj);
                    return;
                }
                return Promise.resolve(tabObj);
            }
        };
    }

    globalThis.chrome = api;
    globalThis.browser = api;
})
)JS";

// ---- Scoped Hooda WebExtensions Native Bridge Functions ----
// All functions read extensionId strictly from C++ ContextOpaque (never from JS arguments!).

static QString verifiedExtIdFromCtx(JSContext *ctx, bool requirePopup = false) {
    auto *op = opaqueFromCtx(ctx);
    if (!op || op->extensionId.isEmpty()) return QString();
    if (!op->isPopup && !op->isContentScript) return QString();
    if (requirePopup && !op->isPopup) return QString();
    return op->extensionId;
}

static JSValue jsExtStorageGet(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const QString extId = verifiedExtIdFromCtx(ctx);
    if (extId.isEmpty()) return qStringToJS(ctx, QStringLiteral("{}"));
    if (!Hooda::ExtensionManager::instance().hasPermission(extId, QStringLiteral("storage"))) {
        return qStringToJS(ctx, QStringLiteral("{}"));
    }
    QStringList keys;
    if (argc >= 1) {
        const QJsonDocument kd = QJsonDocument::fromJson(jsToQString(ctx, argv[0]).toUtf8());
        if (kd.isArray()) {
            for (const QJsonValue &v : kd.array()) {
                if (v.isString()) keys.append(v.toString());
            }
        }
    }
    const QJsonObject res = Hooda::ExtensionManager::instance().storageGet(extId, keys);
    return qStringToJS(ctx, QString::fromUtf8(QJsonDocument(res).toJson(QJsonDocument::Compact)));
}

static JSValue jsExtStorageSet(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const QString extId = verifiedExtIdFromCtx(ctx);
    if (extId.isEmpty() || argc < 1) return JS_FALSE;
    if (!Hooda::ExtensionManager::instance().hasPermission(extId, QStringLiteral("storage"))) {
        return JS_FALSE;
    }
    const QJsonDocument idoc = QJsonDocument::fromJson(jsToQString(ctx, argv[0]).toUtf8());
    if (idoc.isObject()) {
        Hooda::ExtensionManager::instance().storageSet(extId, idoc.object());
        return JS_TRUE;
    }
    return JS_FALSE;
}

static JSValue jsExtStorageRemove(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const QString extId = verifiedExtIdFromCtx(ctx);
    if (extId.isEmpty() || argc < 1) return JS_FALSE;
    if (!Hooda::ExtensionManager::instance().hasPermission(extId, QStringLiteral("storage"))) {
        return JS_FALSE;
    }
    QStringList keys;
    const QJsonDocument kd = QJsonDocument::fromJson(jsToQString(ctx, argv[0]).toUtf8());
    if (kd.isArray()) {
        for (const QJsonValue &v : kd.array()) {
            if (v.isString()) keys.append(v.toString());
        }
    }
    Hooda::ExtensionManager::instance().storageRemove(extId, keys);
    return JS_TRUE;
}

static JSValue jsExtStorageClear(JSContext *ctx, JSValueConst, int, JSValueConst *) {
    const QString extId = verifiedExtIdFromCtx(ctx);
    if (extId.isEmpty()) return JS_FALSE;
    if (!Hooda::ExtensionManager::instance().hasPermission(extId, QStringLiteral("storage"))) {
        return JS_FALSE;
    }
    Hooda::ExtensionManager::instance().storageClear(extId);
    return JS_TRUE;
}

static JSValue jsExtGetManifest(JSContext *ctx, JSValueConst, int, JSValueConst *) {
    const QString extId = verifiedExtIdFromCtx(ctx);
    if (extId.isEmpty()) return qStringToJS(ctx, QStringLiteral("{}"));
    const auto *ext = Hooda::ExtensionManager::instance().findById(extId);
    if (!ext) return qStringToJS(ctx, QStringLiteral("{}"));
    return qStringToJS(ctx, QString::fromUtf8(QJsonDocument(ext->rawManifest).toJson(QJsonDocument::Compact)));
}

static JSValue jsExtGetURL(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const QString extId = verifiedExtIdFromCtx(ctx);
    if (extId.isEmpty() || argc < 1) return qStringToJS(ctx, QString());
    return qStringToJS(ctx, Hooda::ExtensionManager::instance().resolveExtensionUrl(
                                extId, jsToQString(ctx, argv[0])));
}

static JSValue jsExtGetI18n(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const QString extId = verifiedExtIdFromCtx(ctx);
    if (extId.isEmpty() || argc < 1) return qStringToJS(ctx, QString());
    return qStringToJS(ctx, Hooda::ExtensionManager::instance().getI18nMessage(
                                extId, jsToQString(ctx, argv[0])));
}

static JSValue jsExtHasPermission(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const QString extId = verifiedExtIdFromCtx(ctx);
    if (extId.isEmpty() || argc < 1) return JS_FALSE;
    return JS_NewBool(ctx, Hooda::ExtensionManager::instance().hasPermission(
                               extId, jsToQString(ctx, argv[0])));
}

static JSValue jsExtTabsQuery(JSContext *ctx, JSValueConst, int, JSValueConst *) {
    // Only extension popup contexts may call tabs.query (never web pages or content scripts)
    const QString extId = verifiedExtIdFromCtx(ctx, true /*requirePopup*/);
    if (extId.isEmpty()) return qStringToJS(ctx, QStringLiteral("[]"));
    const bool allowUrlTitle = Hooda::ExtensionManager::instance().hasPermission(extId, QStringLiteral("tabs")) ||
                               Hooda::ExtensionManager::instance().hasPermission(extId, QStringLiteral("activeTab"));
    QJsonArray tabs = Hooda::ExtensionManager::instance().queryTabs();
    if (!allowUrlTitle) {
        QJsonArray redacted;
        for (const QJsonValue &v : tabs) {
            QJsonObject o = v.toObject();
            o.remove(QStringLiteral("url"));
            o.remove(QStringLiteral("title"));
            redacted.append(o);
        }
        tabs = redacted;
    }
    return qStringToJS(ctx, QString::fromUtf8(QJsonDocument(tabs).toJson(QJsonDocument::Compact)));
}

static JSValue jsExtTabsCreate(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const QString extId = verifiedExtIdFromCtx(ctx, true /*requirePopup*/);
    if (extId.isEmpty() || argc < 1) return JS_UNDEFINED;
    const QString urlStr = jsToQString(ctx, argv[0]);
    const QUrl u(urlStr);
    const QString scheme = u.scheme().toLower();
    if (scheme == QLatin1String("http") || scheme == QLatin1String("https") || scheme == QLatin1String("about")) {
        Hooda::ExtensionManager::instance().requestCreateTab(urlStr);
    }
    return JS_UNDEFINED;
}

// ---- Security Helpers (SOP / CORS / Forbidden Headers) ----

QString Runtime::originOfUrl(const QUrl &url) {
    if (!url.isValid()) return QStringLiteral("null");
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) {
        return QStringLiteral("null");
    }
    const QString host = url.host().toLower();
    if (host.isEmpty()) return QStringLiteral("null");
    const int port = url.port(-1);
    const int defPort = (scheme == QLatin1String("https")) ? 443 : 80;
    if (port != -1 && port != defPort) {
        return QStringLiteral("%1://%2:%3").arg(scheme, host).arg(port);
    }
    return QStringLiteral("%1://%2").arg(scheme, host);
}

bool Runtime::isForbiddenRequestHeader(const QByteArray &lowerHeaderName) {
    if (lowerHeaderName.startsWith("proxy-") || lowerHeaderName.startsWith("sec-")) {
        return true;
    }
    static const QSet<QByteArray> kForbidden = {
        "accept-charset", "accept-encoding",
        "access-control-request-headers", "access-control-request-method",
        "connection", "content-length", "cookie", "cookie2",
        "date", "dnt", "expect", "host", "keep-alive",
        "origin", "referer", "te", "trailer", "transfer-encoding",
        "upgrade", "via"
    };
    return kForbidden.contains(lowerHeaderName);
}

static bool isCorsSafelistedResponseHeader(const QByteArray &lowerHeaderName) {
    static const QSet<QByteArray> kSafelisted = {
        "cache-control", "content-language", "content-length",
        "content-type", "expires", "last-modified", "pragma"
    };
    return kSafelisted.contains(lowerHeaderName);
}

// ---- Runtime Implementation ----

Runtime::Runtime(KHTMLPart *part, QObject *parent)
    : QObject(parent), m_part(part) {
    m_clock.start();
}

KHTMLPart *Runtime::part() const {
    return m_part;
}

Runtime::~Runtime() {
    clear();
}

bool Runtime::isExecutionTimedOut() const {
    return m_evalGuardActive && m_evalGuard.elapsed() > 5000;
}

bool Runtime::hasPrivateStorageKey(const QString &fullKey) const {
    return m_privateLocalStorage.contains(fullKey);
}

QString Runtime::getPrivateStorageValue(const QString &fullKey) const {
    return m_privateLocalStorage.value(fullKey);
}

void Runtime::setPrivateStorageValue(const QString &fullKey, const QString &value) {
    m_privateLocalStorage.insert(fullKey, value);
}

void Runtime::removePrivateStorageKey(const QString &fullKey) {
    m_privateLocalStorage.remove(fullKey);
}

void Runtime::clearPrivateStorageOrigin(const QString &originPrefix) {
    for (auto it = m_privateLocalStorage.begin(); it != m_privateLocalStorage.end();) {
        if (it.key().startsWith(originPrefix)) {
            it = m_privateLocalStorage.erase(it);
        } else {
            ++it;
        }
    }
}

void Runtime::unregisterWrapper(NodeWrapper *w) {
    m_liveWrappers.remove(w);
}

void Runtime::detachAllWrappedNodes() {
    const auto wrappers = m_liveWrappers;
    m_liveWrappers.clear();
    for (NodeWrapper *w : wrappers) {
        if (!w) continue;
        if (!w->detached && w->node) {
            w->node->deref();
            w->node = nullptr;
            w->detached = true;
        }
        w->rt = nullptr;
    }
}

void Runtime::ensureInitialized() {
    if (m_ctx) return;

    m_rt = JS_NewRuntime();
    JS_SetMemoryLimit(m_rt, 128 * 1024 * 1024);
    JS_SetMaxStackSize(m_rt, 2 * 1024 * 1024);
    JS_SetInterruptHandler(m_rt, interruptHandler, this);

    if (g_nodeClassId == 0) {
        JS_NewClassID(m_rt, &g_nodeClassId);
    }
    JS_NewClass(m_rt, g_nodeClassId, &g_nodeClassDef);

    m_ctx = createStandardContext(QString(), false, false);
    m_mainOpaque = opaqueFromCtx(m_ctx);
}

JSContext *Runtime::createStandardContext(const QString &extId, bool isPopup, bool isContentScript) {
    JSContext *ctx = JS_NewContext(m_rt);
    auto *opaque = new ContextOpaque();
    opaque->runtime = this;
    opaque->extensionId = extId;
    opaque->isPopup = isPopup;
    opaque->isContentScript = isContentScript;
    JS_SetContextOpaque(ctx, opaque);
    m_contextOpaques.append(opaque);

    opaque->nodeProto = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, opaque->nodeProto, g_nodeProtoFuncs,
                               static_cast<int>(sizeof(g_nodeProtoFuncs) / sizeof(g_nodeProtoFuncs[0])));
    JS_SetClassProto(ctx, g_nodeClassId, JS_DupValue(ctx, opaque->nodeProto));

    installGlobals(ctx, opaque);
    installWebBootstrap(ctx);
    return ctx;
}

void Runtime::installGlobals(JSContext *ctx, ContextOpaque *opaque) {
    JSValue global = JS_GetGlobalObject(ctx);

    JS_SetPropertyStr(ctx, global, "__NexusNodeProto", JS_DupValue(ctx, opaque->nodeProto));

    // document
    opaque->documentObj = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, opaque->documentObj, g_documentFuncs,
                               static_cast<int>(sizeof(g_documentFuncs) / sizeof(g_documentFuncs[0])));
    JS_SetPropertyStr(ctx, global, "document", JS_DupValue(ctx, opaque->documentObj));

    // console
    JSValue consoleObj = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, consoleObj, "log", JS_NewCFunctionMagic(ctx, jsConsoleLogImpl, "log", 1, JS_CFUNC_generic_magic, 0));
    JS_SetPropertyStr(ctx, consoleObj, "info", JS_NewCFunctionMagic(ctx, jsConsoleLogImpl, "info", 1, JS_CFUNC_generic_magic, 1));
    JS_SetPropertyStr(ctx, consoleObj, "warn", JS_NewCFunctionMagic(ctx, jsConsoleLogImpl, "warn", 1, JS_CFUNC_generic_magic, 2));
    JS_SetPropertyStr(ctx, consoleObj, "error", JS_NewCFunctionMagic(ctx, jsConsoleLogImpl, "error", 1, JS_CFUNC_generic_magic, 3));
    JS_SetPropertyStr(ctx, consoleObj, "debug", JS_NewCFunctionMagic(ctx, jsConsoleLogImpl, "debug", 1, JS_CFUNC_generic_magic, 4));
    JS_SetPropertyStr(ctx, global, "console", consoleObj);

    // performance
    JSValue perfObj = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, perfObj, "now", JS_NewCFunction(ctx, jsPerformanceNow, "now", 0));
    JS_SetPropertyStr(ctx, global, "performance", perfObj);

    // Timers & base64 & alerts & window events
    JS_SetPropertyStr(ctx, global, "setTimeout", JS_NewCFunctionMagic(ctx, jsSetTimerImpl, "setTimeout", 2, JS_CFUNC_generic_magic, 0));
    JS_SetPropertyStr(ctx, global, "setInterval", JS_NewCFunctionMagic(ctx, jsSetTimerImpl, "setInterval", 2, JS_CFUNC_generic_magic, 1));
    JS_SetPropertyStr(ctx, global, "clearTimeout", JS_NewCFunction(ctx, jsClearTimer, "clearTimeout", 1));
    JS_SetPropertyStr(ctx, global, "clearInterval", JS_NewCFunction(ctx, jsClearTimer, "clearInterval", 1));
    JS_SetPropertyStr(ctx, global, "atob", JS_NewCFunction(ctx, jsAtob, "atob", 1));
    JS_SetPropertyStr(ctx, global, "btoa", JS_NewCFunction(ctx, jsBtoa, "btoa", 1));
    JS_SetPropertyStr(ctx, global, "alert", JS_NewCFunction(ctx, jsWindowAlert, "alert", 1));
    JS_SetPropertyStr(ctx, global, "confirm", JS_NewCFunction(ctx, jsWindowConfirm, "confirm", 1));
    JS_SetPropertyStr(ctx, global, "prompt", JS_NewCFunction(ctx, jsWindowPrompt, "prompt", 2));
    JS_SetPropertyStr(ctx, global, "scrollTo", JS_NewCFunction(ctx, jsWindowScrollTo, "scrollTo", 2));
    JS_SetPropertyStr(ctx, global, "addEventListener", JS_NewCFunction(ctx, jsNodeAddEventListener, "addEventListener", 3));
    JS_SetPropertyStr(ctx, global, "removeEventListener", JS_NewCFunction(ctx, jsNodeRemoveEventListener, "removeEventListener", 3));

    // Internal native hooks for web standard bootstrap (NO extension hooks on normal pages!)
    JS_SetPropertyStr(ctx, global, "__nnSetStyle", JS_NewCFunction(ctx, jsNativeSetStyle, "__nnSetStyle", 3));
    JS_SetPropertyStr(ctx, global, "__nnGetStyle", JS_NewCFunction(ctx, jsNativeGetStyle, "__nnGetStyle", 2));
    JS_SetPropertyStr(ctx, global, "__nnGetComputedStyle", JS_NewCFunction(ctx, jsNativeGetComputedStyle, "__nnGetComputedStyle", 2));
    JS_SetPropertyStr(ctx, global, "__nnFetch", JS_NewCFunction(ctx, jsNativeFetch, "__nnFetch", 7));
    JS_SetPropertyStr(ctx, global, "__nnCryptoRandomBytes", JS_NewCFunction(ctx, jsCryptoRandomBytes, "__nnCryptoRandomBytes", 1));
    JS_SetPropertyStr(ctx, global, "__nnGetHref", JS_NewCFunction(ctx, jsLocationGetHref, "__nnGetHref", 0));
    JS_SetPropertyStr(ctx, global, "__nnNavigate", JS_NewCFunction(ctx, jsLocationNavigate, "__nnNavigate", 1));
    JS_SetPropertyStr(ctx, global, "__nnLocalGet", JS_NewCFunctionMagic(ctx, jsStorageGet, "__nnLocalGet", 1, JS_CFUNC_generic_magic, 1));
    JS_SetPropertyStr(ctx, global, "__nnLocalSet", JS_NewCFunctionMagic(ctx, jsStorageSet, "__nnLocalSet", 2, JS_CFUNC_generic_magic, 1));
    JS_SetPropertyStr(ctx, global, "__nnLocalRemove", JS_NewCFunctionMagic(ctx, jsStorageRemove, "__nnLocalRemove", 1, JS_CFUNC_generic_magic, 1));
    JS_SetPropertyStr(ctx, global, "__nnLocalClear", JS_NewCFunctionMagic(ctx, jsStorageClear, "__nnLocalClear", 0, JS_CFUNC_generic_magic, 1));

    // Dynamic viewport getters on window
    const JSCFunctionListEntry winMetrics[] = {
        JS_CGETSET_MAGIC_DEF("innerWidth", jsWindowMetrics, nullptr, 0),
        JS_CGETSET_MAGIC_DEF("innerHeight", jsWindowMetrics, nullptr, 1),
        JS_CGETSET_MAGIC_DEF("outerWidth", jsWindowMetrics, nullptr, 0),
        JS_CGETSET_MAGIC_DEF("outerHeight", jsWindowMetrics, nullptr, 1),
        JS_CGETSET_MAGIC_DEF("scrollX", jsWindowMetrics, nullptr, 2),
        JS_CGETSET_MAGIC_DEF("scrollY", jsWindowMetrics, nullptr, 3),
        JS_CGETSET_MAGIC_DEF("pageXOffset", jsWindowMetrics, nullptr, 2),
        JS_CGETSET_MAGIC_DEF("pageYOffset", jsWindowMetrics, nullptr, 3),
    };
    JS_SetPropertyFunctionList(ctx, global, winMetrics,
                               static_cast<int>(sizeof(winMetrics) / sizeof(winMetrics[0])));

    JS_FreeValue(ctx, global);
}

void Runtime::installWebBootstrap(JSContext *ctx) {
    JSValue res = JS_Eval(ctx, kWebBootstrapJS, std::strlen(kWebBootstrapJS),
                          "<nexus-bootstrap>", JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(res)) {
        reportException(QStringLiteral("bootstrap"), ctx);
    }
    JS_FreeValue(ctx, res);
}

void Runtime::installExtensionApi(JSContext *ctx, const QString &extId, bool allowTabs) {
    if (!ctx || extId.isEmpty()) return;
    JSValue factory = JS_Eval(ctx, kExtensionApiBootstrapJS, std::strlen(kExtensionApiBootstrapJS),
                              "<hooda-ext-api>", JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(factory)) {
        reportException(QStringLiteral("ext-api-bootstrap"), ctx);
        JS_FreeValue(ctx, factory);
        return;
    }

    JSValue bridge = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, bridge, "storageGet", JS_NewCFunction(ctx, jsExtStorageGet, "storageGet", 1));
    JS_SetPropertyStr(ctx, bridge, "storageSet", JS_NewCFunction(ctx, jsExtStorageSet, "storageSet", 1));
    JS_SetPropertyStr(ctx, bridge, "storageRemove", JS_NewCFunction(ctx, jsExtStorageRemove, "storageRemove", 1));
    JS_SetPropertyStr(ctx, bridge, "storageClear", JS_NewCFunction(ctx, jsExtStorageClear, "storageClear", 0));
    JS_SetPropertyStr(ctx, bridge, "getManifest", JS_NewCFunction(ctx, jsExtGetManifest, "getManifest", 0));
    JS_SetPropertyStr(ctx, bridge, "getURL", JS_NewCFunction(ctx, jsExtGetURL, "getURL", 1));
    JS_SetPropertyStr(ctx, bridge, "getI18n", JS_NewCFunction(ctx, jsExtGetI18n, "getI18n", 1));
    JS_SetPropertyStr(ctx, bridge, "hasPermission", JS_NewCFunction(ctx, jsExtHasPermission, "hasPermission", 1));
    if (allowTabs) {
        JS_SetPropertyStr(ctx, bridge, "tabsQuery", JS_NewCFunction(ctx, jsExtTabsQuery, "tabsQuery", 0));
        JS_SetPropertyStr(ctx, bridge, "tabsCreate", JS_NewCFunction(ctx, jsExtTabsCreate, "tabsCreate", 1));
    }

    JSValue args[3] = {
        qStringToJS(ctx, extId),
        bridge,
        JS_NewBool(ctx, allowTabs)
    };
    JSValue ret = JS_Call(ctx, factory, JS_UNDEFINED, 3, args);
    if (JS_IsException(ret)) {
        reportException(QStringLiteral("ext-api-init"), ctx);
    }
    JS_FreeValue(ctx, ret);
    JS_FreeValue(ctx, args[0]);
    JS_FreeValue(ctx, args[1]);
    JS_FreeValue(ctx, args[2]);
    JS_FreeValue(ctx, factory);
}

void Runtime::enableExtensionPopupApi(const QString &extId) {
    if (extId.isEmpty()) return;
    ensureInitialized();
    if (!m_ctx || !m_mainOpaque) return;
    m_mainOpaque->extensionId = extId;
    m_mainOpaque->isPopup = true;
    installExtensionApi(m_ctx, extId, true /*allowTabs*/);
}

JSContext *Runtime::ensureIsolatedWorld(const QString &extId) {
    ensureInitialized();
    auto it = m_isolatedWorlds.constFind(extId);
    if (it != m_isolatedWorlds.cend() && it.value()) {
        return it.value();
    }
    JSContext *isoCtx = createStandardContext(extId, false /*isPopup*/, true /*isContentScript*/);
    installExtensionApi(isoCtx, extId, false /*allowTabs - Chrome forbids tabs.* in content scripts*/);
    m_isolatedWorlds.insert(extId, isoCtx);
    return isoCtx;
}

QVariant Runtime::evaluateContentScript(const QString &extId, const QString &filename, const QString &code) {
    if (extId.isEmpty()) return QVariant();
    JSContext *isoCtx = ensureIsolatedWorld(extId);
    if (!isoCtx) return QVariant();

    const QByteArray src = code.toUtf8();
    const QByteArray fname = (filename.isEmpty() ? QStringLiteral("<content-script>") : filename).toUtf8();

    const QString prevScriptUrl = m_currentScriptUrl;
    m_currentScriptUrl = filename;
    m_evalGuard.start();
    m_evalGuardActive = true;
    JSValue val = JS_Eval(isoCtx, src.constData(), static_cast<size_t>(src.size()),
                          fname.constData(), JS_EVAL_TYPE_GLOBAL);
    m_evalGuardActive = false;
    m_currentScriptUrl = prevScriptUrl;

    if (JS_IsException(val)) {
        reportException(filename.isEmpty() ? QStringLiteral("<content-script>") : filename, isoCtx);
        JS_FreeValue(isoCtx, val);
        return QVariant();
    }

    QVariant result;
    if (JS_IsBool(val)) {
        result = (JS_ToBool(isoCtx, val) != 0);
    } else if (JS_IsNumber(val)) {
        double d = 0;
        JS_ToFloat64(isoCtx, &d, val);
        result = d;
    } else if (JS_IsString(val)) {
        result = jsToQString(isoCtx, val);
    }
    JS_FreeValue(isoCtx, val);

    pumpMicrotasks();
    if (m_part && m_part->document().handle()) {
        static_cast<DOM::DocumentImpl *>(m_part->document().handle())->updateRendering();
    }
    return result;
}

void Runtime::clearTimersAndRequests() {
    for (auto it = m_timers.begin(); it != m_timers.end(); ++it) {
        if (it.value().timer) {
            it.value().timer->stop();
            it.value().timer->deleteLater();
        }
        if (it.value().ctx) {
            JS_FreeValue(it.value().ctx, it.value().callback);
        }
    }
    m_timers.clear();

    for (FetchEntry *fe : m_fetches) {
        if (fe->reply) {
            fe->reply->disconnect(this);
            fe->reply->abort();
            fe->reply->deleteLater();
        }
        if (fe->ctx) {
            JS_FreeValue(fe->ctx, fe->resolveFn);
            JS_FreeValue(fe->ctx, fe->rejectFn);
        }
        delete fe;
    }
    m_fetches.clear();
}

void Runtime::clearListeners() {
    for (const auto &rec : m_listeners) {
        if (rec.ctx) {
            JS_FreeValue(rec.ctx, rec.callback);
        }
    }
    m_listeners.clear();
}

void Runtime::clear() {
    clearTimersAndRequests();
    clearListeners();
    detachAllWrappedNodes();
    m_sessionStorage.clear();

    for (auto it = m_isolatedWorlds.begin(); it != m_isolatedWorlds.end(); ++it) {
        JSContext *isoCtx = it.value();
        if (isoCtx) {
            if (auto *op = opaqueFromCtx(isoCtx)) {
                JS_FreeValue(isoCtx, op->documentObj);
                op->documentObj = JS_UNDEFINED;
                JS_FreeValue(isoCtx, op->nodeProto);
                op->nodeProto = JS_UNDEFINED;
            }
            JS_FreeContext(isoCtx);
        }
    }
    m_isolatedWorlds.clear();

    if (m_ctx) {
        if (m_mainOpaque) {
            JS_FreeValue(m_ctx, m_mainOpaque->documentObj);
            m_mainOpaque->documentObj = JS_UNDEFINED;
            JS_FreeValue(m_ctx, m_mainOpaque->nodeProto);
            m_mainOpaque->nodeProto = JS_UNDEFINED;
        }
        JS_FreeContext(m_ctx);
        m_ctx = nullptr;
        m_mainOpaque = nullptr;
    }
    for (ContextOpaque *op : m_contextOpaques) {
        delete op;
    }
    m_contextOpaques.clear();

    if (m_rt) {
        JS_FreeRuntime(m_rt);
        m_rt = nullptr;
    }
}

JSValue Runtime::wrapNode(DOM::NodeImpl *node) {
    return wrapNodeInContext(m_ctx, node);
}

JSValue Runtime::wrapNodeInContext(JSContext *ctx, DOM::NodeImpl *node) {
    if (!node || !ctx) return JS_NULL;
    auto *op = opaqueFromCtx(ctx);
    if (node->nodeType() == DOM::Node::DOCUMENT_NODE) {
        return op ? JS_DupValue(ctx, op->documentObj) : JS_NULL;
    }
    JSValue obj = JS_NewObjectClass(ctx, g_nodeClassId);
    if (JS_IsException(obj)) return obj;
    node->ref();
    auto *w = new NodeWrapper();
    w->rt = this;
    w->node = node;
    w->detached = false;
    m_liveWrappers.insert(w);
    JS_SetOpaque(obj, w);
    return obj;
}

DOM::NodeImpl *Runtime::unwrapNode(JSValueConst val) const {
    if (!JS_IsObject(val)) return nullptr;
    auto *w = static_cast<NodeWrapper *>(JS_GetOpaque(val, g_nodeClassId));
    return (w && !w->detached) ? w->node : nullptr;
}

void Runtime::pumpMicrotasks() {
    if (!m_rt || !m_ctx) return;
    JSContext *jobCtx = nullptr;
    int budget = 512;
    while (budget-- > 0) {
        int r = JS_ExecutePendingJob(m_rt, &jobCtx);
        if (r == 0) break;
        if (r < 0) {
            reportException(QStringLiteral("microtask"), jobCtx ? jobCtx : m_ctx);
            break;
        }
    }
}

QVariant Runtime::evaluate(const QString &filename, int /*baseLine*/, const QString &code,
                           DOM::NodeImpl * /*thisNode*/) {
    ensureInitialized();
    const QByteArray src = code.toUtf8();
    const QByteArray fname = (filename.isEmpty() ? QStringLiteral("<inline>") : filename).toUtf8();

    const QString prevScriptUrl = m_currentScriptUrl;
    m_currentScriptUrl = filename;
    m_evalGuard.start();
    m_evalGuardActive = true;
    JSValue val = JS_Eval(m_ctx, src.constData(), static_cast<size_t>(src.size()),
                          fname.constData(), JS_EVAL_TYPE_GLOBAL);
    m_evalGuardActive = false;
    m_currentScriptUrl = prevScriptUrl;

    if (JS_IsException(val)) {
        reportException(filename.isEmpty() ? QStringLiteral("<script>") : filename, m_ctx);
        JS_FreeValue(m_ctx, val);
        return QVariant();
    }

    QVariant result;
    if (JS_IsBool(val)) {
        result = (JS_ToBool(m_ctx, val) != 0);
    } else if (JS_IsNumber(val)) {
        double d = 0;
        JS_ToFloat64(m_ctx, &d, val);
        result = d;
    } else if (JS_IsString(val)) {
        result = jsToQString(m_ctx, val);
    }
    JS_FreeValue(m_ctx, val);

    pumpMicrotasks();
    if (m_part && m_part->document().handle()) {
        static_cast<DOM::DocumentImpl *>(m_part->document().handle())->updateRendering();
    }
    return result;
}

QString Runtime::evaluateForConsole(const QString &code) {
    ensureInitialized();
    const QByteArray src = code.toUtf8();
    m_evalGuard.start();
    m_evalGuardActive = true;
    JSValue val = JS_Eval(m_ctx, src.constData(), static_cast<size_t>(src.size()),
                          "<console>", JS_EVAL_TYPE_GLOBAL);
    m_evalGuardActive = false;

    if (JS_IsException(val)) {
        JSValue exc = JS_GetException(m_ctx);
        const QString err = jsToQString(m_ctx, exc);
        JS_FreeValue(m_ctx, exc);
        JS_FreeValue(m_ctx, val);
        logConsole(QStringLiteral("error"), err);
        return QStringLiteral("Uncaught ") + err;
    }

    QString out;
    if (JS_IsUndefined(val)) {
        out = QStringLiteral("undefined");
    } else if (JS_IsNull(val)) {
        out = QStringLiteral("null");
    } else if (JS_IsObject(val) && !JS_IsFunction(m_ctx, val)) {
        JSValue j = JS_JSONStringify(m_ctx, val, JS_UNDEFINED, JS_UNDEFINED);
        out = (!JS_IsException(j) && JS_IsString(j)) ? jsToQString(m_ctx, j) : jsToQString(m_ctx, val);
        JS_FreeValue(m_ctx, j);
    } else {
        out = jsToQString(m_ctx, val);
    }
    JS_FreeValue(m_ctx, val);
    pumpMicrotasks();
    if (m_part && m_part->document().handle()) {
        static_cast<DOM::DocumentImpl *>(m_part->document().handle())->updateRendering();
    }
    return out;
}

DOM::EventListener *Runtime::createHTMLEventHandler(const QString &sourceUrl,
                                                    const QString & /*name*/,
                                                    const QString &code,
                                                    DOM::NodeImpl *node) {
    ensureInitialized();
    return new InlineEventListener(this, node, code, sourceUrl);
}

void Runtime::registerEventListener(JSContext *ctx, DOM::NodeImpl *target, const QString &type,
                                    JSValueConst callback, bool useCapture) {
    if (!ctx || !target) return;
    JSValue dup = JS_DupValue(ctx, callback);
    DOM::EventListener *domListener = nullptr;
    auto *doc = docImplFromCtx(ctx);
    // Lifecycle events on document/window are dispatched directly via dispatchWindowEvent()
    // so we avoid double-firing with KHTML's internal DOM event table.
    const bool isWindowLifecycle = (target == doc &&
        (type == QLatin1String("DOMContentLoaded") || type == QLatin1String("load")));
    if (!isWindowLifecycle) {
        domListener = new CallbackEventListener(this, ctx, target, dup);
        target->addEventListener(DOM::EventName::fromString(DOM::DOMString(type)), domListener, useCapture);
    }

    ListenerRecord rec;
    rec.target = target;
    rec.eventType = type;
    rec.ctx = ctx;
    rec.callback = dup;
    rec.useCapture = useCapture;
    rec.domListener = domListener;
    m_listeners.append(rec);
}

void Runtime::unregisterEventListener(JSContext *ctx, DOM::NodeImpl *target, const QString &type,
                                      JSValueConst callback, bool useCapture) {
    if (!ctx || !target) return;
    for (int i = m_listeners.size() - 1; i >= 0; --i) {
        const auto &rec = m_listeners[i];
        if (rec.ctx == ctx && rec.target == target && rec.eventType == type && rec.useCapture == useCapture &&
            JS_VALUE_GET_PTR(rec.callback) == JS_VALUE_GET_PTR(callback)) {
            if (rec.domListener) {
                target->removeEventListener(DOM::EventName::fromString(DOM::DOMString(type)),
                                            rec.domListener, useCapture);
            }
            JS_FreeValue(ctx, rec.callback);
            m_listeners.removeAt(i);
        }
    }
}

static JSValue buildEventJSObject(JSContext *ctx, Runtime *rt, DOM::Event &evt) {
    JSValue ev = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, ev, "type", qStringToJS(ctx, evt.type().string()));
    JS_SetPropertyStr(ctx, ev, "bubbles", JS_NewBool(ctx, evt.bubbles()));
    JS_SetPropertyStr(ctx, ev, "cancelable", JS_NewBool(ctx, evt.cancelable()));
    JS_SetPropertyStr(ctx, ev, "defaultPrevented", JS_FALSE);
    JS_SetPropertyStr(ctx, ev, "target", rt->wrapNodeInContext(ctx, evt.target().handle()));
    JS_SetPropertyStr(ctx, ev, "currentTarget", rt->wrapNodeInContext(ctx, evt.currentTarget().handle()));
    const char *methods = "(function(e){ e.preventDefault=function(){this.defaultPrevented=true;}; e.stopPropagation=function(){this._stopped=true;}; })";
    JSValue fn = JS_Eval(ctx, methods, std::strlen(methods), "<ev>", JS_EVAL_TYPE_GLOBAL);
    if (!JS_IsException(fn)) {
        JSValue r = JS_Call(ctx, fn, JS_UNDEFINED, 1, &ev);
        JS_FreeValue(ctx, r);
    }
    JS_FreeValue(ctx, fn);
    return ev;
}

void Runtime::invokeListener(JSContext *ctx, DOM::NodeImpl *target, JSValueConst callback, DOM::Event &evt) {
    if (!ctx || !JS_IsFunction(ctx, callback)) return;
    JSValue thisObj = target ? wrapNodeInContext(ctx, target) : JS_GetGlobalObject(ctx);
    JSValue evObj = buildEventJSObject(ctx, this, evt);

    m_evalGuard.start();
    m_evalGuardActive = true;
    JSValue res = JS_Call(ctx, callback, thisObj, 1, &evObj);
    m_evalGuardActive = false;

    if (JS_IsException(res)) {
        reportException(QStringLiteral("eventListener"), ctx);
    }
    JSValue dp = JS_GetPropertyStr(ctx, evObj, "defaultPrevented");
    if (JS_ToBool(ctx, dp)) evt.preventDefault();
    JS_FreeValue(ctx, dp);

    JS_FreeValue(ctx, res);
    JS_FreeValue(ctx, evObj);
    JS_FreeValue(ctx, thisObj);
    pumpMicrotasks();
}

void Runtime::invokeInlineHandler(DOM::NodeImpl *target, const QString &code,
                                  const QString &sourceUrl, DOM::Event &evt) {
    ensureInitialized();
    const QByteArray wrapped = QStringLiteral("(function(event){ %1 })").arg(code).toUtf8();
    const QByteArray fname = (sourceUrl.isEmpty() ? QStringLiteral("<handler>") : sourceUrl).toUtf8();

    JSValue fn = JS_Eval(m_ctx, wrapped.constData(), static_cast<size_t>(wrapped.size()),
                         fname.constData(), JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(fn)) {
        reportException(QStringLiteral("inlineHandler"), m_ctx);
        JS_FreeValue(m_ctx, fn);
        return;
    }

    JSValue thisObj = target ? wrapNodeInContext(m_ctx, target) : JS_GetGlobalObject(m_ctx);
    JSValue evObj = buildEventJSObject(m_ctx, this, evt);

    m_evalGuard.start();
    m_evalGuardActive = true;
    JSValue res = JS_Call(m_ctx, fn, thisObj, 1, &evObj);
    m_evalGuardActive = false;

    if (JS_IsException(res)) {
        reportException(QStringLiteral("inlineHandler"), m_ctx);
    } else if (JS_IsBool(res) && !JS_ToBool(m_ctx, res)) {
        evt.preventDefault();
    }
    JSValue dp = JS_GetPropertyStr(m_ctx, evObj, "defaultPrevented");
    if (JS_ToBool(m_ctx, dp)) evt.preventDefault();
    JS_FreeValue(m_ctx, dp);

    JS_FreeValue(m_ctx, res);
    JS_FreeValue(m_ctx, evObj);
    JS_FreeValue(m_ctx, thisObj);
    JS_FreeValue(m_ctx, fn);
    pumpMicrotasks();
}

void Runtime::dispatchWindowEvent(const QString &eventName) {
    if (!m_ctx) return;
    auto *doc = docImplFromCtx(m_ctx);
    // Snapshot callbacks first in case a listener adds/removes listeners during iteration
    struct PendingCb {
        JSContext *ctx;
        JSValue cb;
    };
    QVector<PendingCb> cbs;
    for (int i = 0; i < m_listeners.size(); ++i) {
        if (m_listeners[i].eventType == eventName && m_listeners[i].target == doc && m_listeners[i].ctx) {
            cbs.append({ m_listeners[i].ctx, JS_DupValue(m_listeners[i].ctx, m_listeners[i].callback) });
        }
    }
    for (const auto &item : cbs) {
        JSContext *ctx = item.ctx;
        auto *op = opaqueFromCtx(ctx);
        JSValue global = JS_GetGlobalObject(ctx);
        JSValue ev = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, ev, "type", qStringToJS(ctx, eventName));
        JS_SetPropertyStr(ctx, ev, "target", op ? JS_DupValue(ctx, op->documentObj) : JS_NULL);
        JS_SetPropertyStr(ctx, ev, "currentTarget", JS_DupValue(ctx, global));
        m_evalGuard.start();
        m_evalGuardActive = true;
        JSValue r = JS_Call(ctx, item.cb, global, 1, &ev);
        m_evalGuardActive = false;
        if (JS_IsException(r)) reportException(eventName, ctx);
        JS_FreeValue(ctx, r);
        JS_FreeValue(ctx, ev);
        JS_FreeValue(ctx, global);
        JS_FreeValue(ctx, item.cb);
    }

    // Also invoke window.onload = fn on main page context when dispatching "load"
    if (eventName == QLatin1String("load")) {
        JSValue global = JS_GetGlobalObject(m_ctx);
        JSValue onloadFn = JS_GetPropertyStr(m_ctx, global, "onload");
        if (JS_IsFunction(m_ctx, onloadFn)) {
            JSValue ev = JS_NewObject(m_ctx);
            JS_SetPropertyStr(m_ctx, ev, "type", qStringToJS(m_ctx, eventName));
            m_evalGuard.start();
            m_evalGuardActive = true;
            JSValue r = JS_Call(m_ctx, onloadFn, global, 1, &ev);
            m_evalGuardActive = false;
            if (JS_IsException(r)) reportException(QStringLiteral("window.onload"), m_ctx);
            JS_FreeValue(m_ctx, r);
            JS_FreeValue(m_ctx, ev);
        }
        JS_FreeValue(m_ctx, onloadFn);
        JS_FreeValue(m_ctx, global);
    }

    pumpMicrotasks();
    if (doc) {
        doc->updateRendering();
    }
}

int Runtime::createTimer(JSContext *ctx, JSValueConst callback, int delayMs, bool repeating) {
    if (!ctx) return 0;
    const int id = m_nextTimerId++;
    auto *timer = new QTimer(this);
    timer->setSingleShot(!repeating);
    timer->setInterval(qMax(1, delayMs));

    TimerEntry entry;
    entry.timer = timer;
    entry.ctx = ctx;
    entry.callback = JS_DupValue(ctx, callback);
    entry.repeating = repeating;
    m_timers.insert(id, entry);

    connect(timer, &QTimer::timeout, this, [this, id]() {
        if (!m_ctx || !m_timers.contains(id)) return;
        TimerEntry e = m_timers.value(id);
        JSContext *tctx = e.ctx;
        if (!tctx) return;
        JSValue cb = JS_DupValue(tctx, e.callback);
        if (!e.repeating) {
            cancelTimer(id);
        }
        JSValue global = JS_GetGlobalObject(tctx);
        m_evalGuard.start();
        m_evalGuardActive = true;
        JSValue res = JS_Call(tctx, cb, global, 0, nullptr);
        m_evalGuardActive = false;
        if (JS_IsException(res)) {
            reportException(QStringLiteral("timer"), tctx);
        }
        JS_FreeValue(tctx, res);
        JS_FreeValue(tctx, global);
        JS_FreeValue(tctx, cb);
        pumpMicrotasks();
        if (m_part && m_part->document().handle()) {
            static_cast<DOM::DocumentImpl *>(m_part->document().handle())->updateRendering();
        }
    });

    timer->start();
    return id;
}

void Runtime::cancelTimer(int id) {
    if (!m_timers.contains(id)) return;
    TimerEntry e = m_timers.take(id);
    if (e.timer) {
        e.timer->stop();
        e.timer->deleteLater();
    }
    if (e.ctx) {
        JS_FreeValue(e.ctx, e.callback);
    }
}

void Runtime::startFetch(JSContext *ctx, const QString &urlStr, const QString &method,
                         const QString &headersJson, const QByteArray &body,
                         const QString &credentials,
                         JSValueConst resolveFn, JSValueConst rejectFn) {
    if (!ctx) return;
    static constexpr qsizetype kMaxFetchBytes = 32 * 1024 * 1024; // 32 MiB cap

    auto rejectNow = [this, ctx](JSValueConst rej, const QString &reason) {
        JSValue errArg = qStringToJS(ctx, reason);
        JSValue ret = JS_Call(ctx, rej, JS_UNDEFINED, 1, &errArg);
        if (JS_IsException(ret)) reportException(QStringLiteral("fetch"), ctx);
        JS_FreeValue(ctx, ret);
        JS_FreeValue(ctx, errArg);
        pumpMicrotasks();
    };

    const QUrl base = m_part ? m_part->url() : QUrl();
    const QUrl target = base.isValid() ? base.resolved(QUrl(urlStr)) : QUrl(urlStr);
    if (!target.isValid()) {
        rejectNow(rejectFn, QStringLiteral("Invalid URL"));
        return;
    }

    const QString targetScheme = target.scheme().toLower();
    const QString baseScheme = base.scheme().toLower();

    // 1. Strict scheme allowlist: http, https, data; file ONLY when page itself is file://; NEVER qrc:
    if (targetScheme == QLatin1String("data")) {
        const QString raw = target.toString(QUrl::FullyEncoded);
        const int comma = raw.indexOf(QLatin1Char(','));
        if (comma < 5) {
            rejectNow(rejectFn, QStringLiteral("Malformed data: URL"));
            return;
        }
        const QString meta = raw.mid(5, comma - 5);
        const bool isBase64 = meta.endsWith(QLatin1String(";base64"), Qt::CaseInsensitive);
        QString mime = isBase64 ? meta.left(meta.length() - 7) : meta;
        const int semi = mime.indexOf(QLatin1Char(';'));
        if (semi >= 0) mime = mime.left(semi);
        if (mime.isEmpty()) mime = QStringLiteral("text/plain;charset=US-ASCII");

        const QByteArray payload = raw.mid(comma + 1).toLatin1();
        const QByteArray decoded = isBase64 ? QByteArray::fromBase64(payload)
                                            : QByteArray::fromPercentEncoding(payload);
        if (decoded.size() > kMaxFetchBytes) {
            rejectNow(rejectFn, QStringLiteral("Response exceeded 32 MB limit"));
            return;
        }
        JSValue resObj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, resObj, "status", JS_NewInt32(ctx, 200));
        JS_SetPropertyStr(ctx, resObj, "statusText", qStringToJS(ctx, QStringLiteral("OK")));
        JS_SetPropertyStr(ctx, resObj, "url", qStringToJS(ctx, target.toString()));
        JS_SetPropertyStr(ctx, resObj, "body", qStringToJS(ctx, QString::fromUtf8(decoded)));
        JSValue hdrs = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, hdrs, "content-type", qStringToJS(ctx, mime));
        JS_SetPropertyStr(ctx, resObj, "headers", hdrs);
        JSValue ret = JS_Call(ctx, resolveFn, JS_UNDEFINED, 1, &resObj);
        if (JS_IsException(ret)) reportException(QStringLiteral("fetch"), ctx);
        JS_FreeValue(ctx, ret);
        JS_FreeValue(ctx, resObj);
        pumpMicrotasks();
        return;
    }

    const bool isHttp = (targetScheme == QLatin1String("http") || targetScheme == QLatin1String("https"));
    const bool isAllowedLocalFile = (targetScheme == QLatin1String("file") && baseScheme == QLatin1String("file"));
    if (!isHttp && !isAllowedLocalFile) {
        rejectNow(rejectFn, QStringLiteral("Fetch blocked: URL scheme '%1:' is not allowed from '%2:'")
                                .arg(targetScheme, baseScheme));
        return;
    }

    // 2. Ad-block / declarativeNetRequest check for network fetches
    if (isHttp && Hooda::ExtensionManager::instance().shouldBlockUrl(target)) {
        rejectNow(rejectFn, QStringLiteral("Blocked by Hooda extension"));
        return;
    }

    // 3. Same-origin / CORS calculation
    const QString baseOrigin = originOfUrl(base);
    const QString targetOrigin = originOfUrl(target);
    const bool isCrossOrigin = isHttp && (baseOrigin == QLatin1String("null") || baseOrigin != targetOrigin);

    QNetworkRequest req(target);
    req.setTransferTimeout(20000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Hooda/0.3"));

    // 4. Credentials / cookies policy: omit cross-origin cookies by default
    const bool sendCookies = (credentials == QLatin1String("include")) ||
                             (credentials == QLatin1String("same-origin") && !isCrossOrigin);
    if (!sendCookies) {
        req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
        req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    }

    // 5. Filter forbidden request headers (Cookie, Host, Origin, Referer, Proxy-*, Sec-*, etc.)
    const QJsonDocument hdoc = QJsonDocument::fromJson(headersJson.toUtf8());
    if (hdoc.isObject()) {
        const QJsonObject ho = hdoc.object();
        for (auto it = ho.begin(); it != ho.end(); ++it) {
            const QByteArray rawName = it.key().trimmed().toLatin1();
            const QByteArray lowerName = rawName.toLower();
            const QByteArray rawVal = it.value().toString().toLatin1();
            if (rawName.isEmpty() || rawName.contains('\r') || rawName.contains('\n') ||
                rawVal.contains('\r') || rawVal.contains('\n')) {
                continue;
            }
            if (isForbiddenRequestHeader(lowerName)) {
                continue;
            }
            req.setRawHeader(rawName, rawVal);
        }
    }

    // Always stamp browser-controlled Origin header on cross-origin HTTP requests
    if (isCrossOrigin) {
        req.setRawHeader("Origin", baseOrigin.toLatin1());
    }

    // 6. Use private QNetworkAccessManager when in a private browsing window
    auto *nam = m_part ? m_part->networkAccessManager() : KIO::TransferJob::networkManager();
    QNetworkReply *reply = nullptr;
    if (method == QLatin1String("POST")) reply = nam->post(req, body);
    else if (method == QLatin1String("PUT")) reply = nam->put(req, body);
    else if (method == QLatin1String("DELETE")) reply = nam->deleteResource(req);
    else if (method == QLatin1String("HEAD")) reply = nam->head(req);
    else reply = nam->get(req);

    auto *fe = new FetchEntry();
    fe->reply = reply;
    fe->ctx = ctx;
    fe->resolveFn = JS_DupValue(ctx, resolveFn);
    fe->rejectFn = JS_DupValue(ctx, rejectFn);
    m_fetches.append(fe);

    // Stream response chunks and enforce 32 MiB response size cap
    connect(reply, &QNetworkReply::readyRead, this, [fe]() {
        if (!fe->reply || fe->tooLarge) return;
        const QByteArray chunk = fe->reply->readAll();
        if (fe->buffer.size() + chunk.size() > kMaxFetchBytes) {
            fe->tooLarge = true;
            fe->buffer.clear();
            fe->reply->abort();
            return;
        }
        fe->buffer.append(chunk);
    });

    connect(reply, &QNetworkReply::finished, this,
            [this, fe, baseOrigin, baseScheme, isCrossOrigin, credentials]() {
        m_fetches.removeAll(fe);
        QNetworkReply *r = fe->reply;
        JSContext *fctx = fe->ctx;
        if (!m_ctx || !fctx || !r) {
            if (r) r->deleteLater();
            delete fe;
            return;
        }

        if (!fe->tooLarge) {
            const QByteArray rem = r->readAll();
            if (fe->buffer.size() + rem.size() > kMaxFetchBytes) {
                fe->tooLarge = true;
                fe->buffer.clear();
            } else {
                fe->buffer.append(rem);
            }
        }

        const QUrl finalUrl = r->url();
        const QString finalScheme = finalUrl.scheme().toLower();
        const bool finalAllowed = (finalScheme == QLatin1String("http") || finalScheme == QLatin1String("https") ||
                                   (finalScheme == QLatin1String("file") && baseScheme == QLatin1String("file")));

        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QString statusText = r->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();

        auto callReject = [&](const QString &msg) {
            JSValue errArg = qStringToJS(fctx, msg);
            JSValue ret = JS_Call(fctx, fe->rejectFn, JS_UNDEFINED, 1, &errArg);
            if (JS_IsException(ret)) reportException(QStringLiteral("fetch"), fctx);
            JS_FreeValue(fctx, ret);
            JS_FreeValue(fctx, errArg);
        };

        if (fe->tooLarge) {
            callReject(QStringLiteral("Fetch failed: response exceeded 32 MB size limit"));
        } else if (!finalAllowed) {
            callReject(QStringLiteral("Fetch blocked: redirected to disallowed scheme '%1:'").arg(finalScheme));
        } else if (r->error() != QNetworkReply::NoError && status == 0) {
            callReject(r->errorString());
        } else {
            const bool finalCrossOrigin = (finalScheme == QLatin1String("http") || finalScheme == QLatin1String("https")) &&
                                          (baseOrigin == QLatin1String("null") || baseOrigin != originOfUrl(finalUrl));
            const bool enforceCors = isCrossOrigin || finalCrossOrigin;

            bool corsOk = true;
            QSet<QByteArray> exposedHeaders;
            bool exposeAllNonForbidden = false;

            if (enforceCors) {
                const QString acao = QString::fromLatin1(r->rawHeader("Access-Control-Allow-Origin")).trimmed();
                const QString acac = QString::fromLatin1(r->rawHeader("Access-Control-Allow-Credentials")).trimmed();
                if (credentials == QLatin1String("include")) {
                    corsOk = (!acao.isEmpty() && acao != QLatin1String("*") &&
                              baseOrigin != QLatin1String("null") && acao == baseOrigin &&
                              acac.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0);
                } else {
                    corsOk = (acao == QLatin1String("*") ||
                              (baseOrigin != QLatin1String("null") && acao == baseOrigin));
                }

                if (corsOk) {
                    const QByteArray aceh = r->rawHeader("Access-Control-Expose-Headers");
                    for (const QByteArray &tok : aceh.split(',')) {
                        const QByteArray h = tok.trimmed().toLower();
                        if (h == "*" && credentials != QLatin1String("include")) {
                            exposeAllNonForbidden = true;
                        } else if (!h.isEmpty()) {
                            exposedHeaders.insert(h);
                        }
                    }
                }
            }

            if (!corsOk) {
                callReject(QStringLiteral("Blocked by CORS policy: No matching 'Access-Control-Allow-Origin' header"));
            } else {
                JSValue resObj = JS_NewObject(fctx);
                JS_SetPropertyStr(fctx, resObj, "status", JS_NewInt32(fctx, status > 0 ? status : 200));
                JS_SetPropertyStr(fctx, resObj, "statusText", qStringToJS(fctx, statusText));
                JS_SetPropertyStr(fctx, resObj, "url", qStringToJS(fctx, finalUrl.toString()));
                JS_SetPropertyStr(fctx, resObj, "body", qStringToJS(fctx, QString::fromUtf8(fe->buffer)));

                JSValue hdrs = JS_NewObject(fctx);
                for (const auto &pair : r->rawHeaderPairs()) {
                    const QByteArray lowerName = pair.first.toLower();
                    // NEVER expose Set-Cookie / Set-Cookie2 to JS (protects HttpOnly cookies)
                    if (lowerName == "set-cookie" || lowerName == "set-cookie2") {
                        continue;
                    }
                    if (enforceCors && !exposeAllNonForbidden &&
                        !isCorsSafelistedResponseHeader(lowerName) &&
                        !exposedHeaders.contains(lowerName)) {
                        continue;
                    }
                    JS_SetPropertyStr(fctx, hdrs, lowerName.constData(),
                                      qStringToJS(fctx, QString::fromLatin1(pair.second)));
                }
                JS_SetPropertyStr(fctx, resObj, "headers", hdrs);

                JSValue ret = JS_Call(fctx, fe->resolveFn, JS_UNDEFINED, 1, &resObj);
                if (JS_IsException(ret)) reportException(QStringLiteral("fetch"), fctx);
                JS_FreeValue(fctx, ret);
                JS_FreeValue(fctx, resObj);
            }
        }

        JS_FreeValue(fctx, fe->resolveFn);
        JS_FreeValue(fctx, fe->rejectFn);
        r->deleteLater();
        delete fe;
        pumpMicrotasks();
    });
}

void Runtime::logConsole(const QString &level, const QString &text) {
    ConsoleHub::instance().emitLog(m_part, level, text);
}

void Runtime::reportException(const QString &contextLabel, JSContext *ctx) {
    JSContext *c = ctx ? ctx : m_ctx;
    if (!c) return;
    JSValue exc = JS_GetException(c);
    QString msg = jsToQString(c, exc);
    if (JS_IsObject(exc)) {
        JSValue stack = JS_GetPropertyStr(c, exc, "stack");
        if (!JS_IsUndefined(stack) && !JS_IsException(stack)) {
            const QString st = jsToQString(c, stack);
            if (!st.isEmpty()) msg += QLatin1Char('\n') + st.left(300);
        }
        JS_FreeValue(c, stack);
    }
    JS_FreeValue(c, exc);
    logConsole(QStringLiteral("error"), QStringLiteral("[%1] %2").arg(contextLabel, msg));
}

} // namespace JS
} // namespace NeoNexus
