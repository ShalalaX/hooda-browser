#ifndef NEONEXUS_COMPAT_KPARTS_SELECTORINTERFACE_H
#define NEONEXUS_COMPAT_KPARTS_SELECTORINTERFACE_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QMap>

namespace KParts {

class SelectorInterface {
public:
    enum QueryMethod {
        None = 0x00,
        SimpleSelectors = 0x01,
        EntireContent = 0x02,
        SelectedContent = 0x04
    };
    Q_DECLARE_FLAGS(QueryMethods, QueryMethod)

    class Element {
    public:
        Element() = default;
        bool isNull() const { return m_tagName.isEmpty(); }
        void setTagName(const QString &tag) { m_tagName = tag; }
        QString tagName() const { return m_tagName; }
        void setAttribute(const QString &name, const QString &val) { m_attrs.insert(name, val); }
        QString attribute(const QString &name, const QString &def = QString()) const { return m_attrs.value(name, def); }
        QStringList attributeNames() const { return m_attrs.keys(); }
        bool hasAttribute(const QString &name) const { return m_attrs.contains(name); }
        void swap(Element &other) { m_tagName.swap(other.m_tagName); m_attrs.swap(other.m_attrs); }
    private:
        QString m_tagName;
        QMap<QString, QString> m_attrs;
    };

    virtual ~SelectorInterface() = default;
    virtual QueryMethods supportedQueryMethods() const { return None; }
    virtual Element querySelector(const QString &, QueryMethod) const { return Element(); }
    virtual QList<Element> querySelectorAll(const QString &, QueryMethod) const { return {}; }
};

Q_DECLARE_OPERATORS_FOR_FLAGS(SelectorInterface::QueryMethods)

} // namespace KParts

Q_DECLARE_INTERFACE(KParts::SelectorInterface, "org.neonexus.SelectorInterface")

#endif
