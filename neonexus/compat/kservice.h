#ifndef NEONEXUS_COMPAT_KSERVICE_H
#define NEONEXUS_COMPAT_KSERVICE_H

#include <QList>
#include <QObject>
#include <QSharedPointer>
#include <QString>
#include <QVariant>

class KService {
public:
    using Ptr = QSharedPointer<KService>;
    using List = QList<Ptr>;

    QString name() const { return m_name; }
    QString library() const { return QString(); }
    QString desktopEntryName() const { return m_name; }
    QString icon() const { return QString(); }
    QString comment() const { return QString(); }
    QStringList serviceTypes() const { return {}; }
    QVariant property(const QString &) const { return QVariant(); }
    bool isValid() const { return false; }

    template <typename T>
    T *createInstance(QWidget * = nullptr, QObject * = nullptr, const QVariantList & = {}, QString * = nullptr) const {
        return nullptr;
    }

    static Ptr serviceByDesktopName(const QString &) { return Ptr(); }
    static Ptr serviceByDesktopPath(const QString &) { return Ptr(); }
    static Ptr serviceByStorageId(const QString &) { return Ptr(); }

private:
    QString m_name;
};

#endif
