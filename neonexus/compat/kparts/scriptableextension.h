#ifndef NEONEXUS_COMPAT_KPARTS_SCRIPTABLEEXTENSION_H
#define NEONEXUS_COMPAT_KPARTS_SCRIPTABLEEXTENSION_H

#include "readonlypart.h"
#include <QVariant>
#include <QVariantList>

namespace KParts {

class ScriptableExtension : public QObject {
    Q_OBJECT
public:
    struct Null {};
    struct Undefined {};
    struct Exception {
        QString message;
        explicit Exception(const QString &msg = QString()) : message(msg) {}
    };
    struct Object {
        ScriptableExtension *owner = nullptr;
        quint64 objId = 0;
        Object() = default;
        Object(ScriptableExtension *o, quint64 id) : owner(o), objId(id) {}
        bool operator==(const Object &other) const { return owner == other.owner && objId == other.objId; }
    };
    struct FunctionRef {
        Object base;
        QString field;
        FunctionRef() = default;
        FunctionRef(const Object &b, const QString &f) : base(b), field(f) {}
        bool operator==(const FunctionRef &other) const { return base == other.base && field == other.field; }
    };

    using ArgList = QVariantList;

    explicit ScriptableExtension(QObject *parent) : QObject(parent) {}
    ~ScriptableExtension() override = default;

    void setHost(ScriptableExtension *host) { m_host = host; }
    ScriptableExtension *host() const { return m_host; }

    enum ScriptLanguage { ECMAScript = 0 };

    virtual QVariant rootObject() { return QVariant(); }
    virtual QVariant encloserForKid(ScriptableExtension *) { return QVariant(); }
    virtual QVariant callAsFunction(ScriptableExtension *, quint64, const ArgList &) { return QVariant(); }
    virtual QVariant callFunctionReference(ScriptableExtension *, quint64, const QString &, const ArgList &) { return QVariant(); }
    virtual QVariant callAsConstructor(ScriptableExtension *, quint64, const ArgList &) { return QVariant(); }
    virtual bool hasProperty(ScriptableExtension *, quint64, const QString &) { return false; }
    virtual QVariant get(ScriptableExtension *, quint64, const QString &) { return QVariant(); }
    virtual bool put(ScriptableExtension *, quint64, const QString &, const QVariant &) { return false; }
    virtual bool removeProperty(ScriptableExtension *, quint64, const QString &) { return false; }
    virtual bool enumerateProperties(ScriptableExtension *, quint64, QStringList *) { return false; }
    virtual bool setException(ScriptableExtension *, const QString &) { return false; }
    virtual QVariant evaluateScript(ScriptableExtension *, quint64, const QString &, ScriptLanguage = ECMAScript) { return QVariant(); }
    virtual bool isScriptLanguageSupported(ScriptLanguage) const { return false; }
    virtual void acquire(quint64) {}
    virtual void release(quint64) {}
    static QVariant acquireValue(const QVariant &v) { return v; }
    static QVariant releaseValue(const QVariant &v) { return v; }

    static ScriptableExtension *childObject(QObject *obj) {
        return obj ? obj->findChild<ScriptableExtension *>(QString(), Qt::FindDirectChildrenOnly) : nullptr;
    }
    static ScriptableExtension *adapterFromLiveConnect(QObject *, class LiveConnectExtension *) {
        return nullptr;
    }

private:
    ScriptableExtension *m_host = nullptr;
};

inline size_t qHash(const ScriptableExtension::Object &o, size_t seed = 0) {
    return ::qHash(reinterpret_cast<quintptr>(o.owner) ^ o.objId, seed);
}
inline size_t qHash(const ScriptableExtension::FunctionRef &f, size_t seed = 0) {
    return qHash(f.base, seed) ^ ::qHash(f.field, seed);
}

} // namespace KParts

Q_DECLARE_METATYPE(KParts::ScriptableExtension::Null)
Q_DECLARE_METATYPE(KParts::ScriptableExtension::Undefined)
Q_DECLARE_METATYPE(KParts::ScriptableExtension::Exception)
Q_DECLARE_METATYPE(KParts::ScriptableExtension::FunctionRef)
Q_DECLARE_METATYPE(KParts::ScriptableExtension::Object)

#endif
