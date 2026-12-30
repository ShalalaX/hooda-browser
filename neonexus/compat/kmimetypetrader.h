#ifndef NEONEXUS_COMPAT_KMIMETYPETRADER_H
#define NEONEXUS_COMPAT_KMIMETYPETRADER_H

#include "kservice.h"

class KMimeTypeTrader {
public:
    static KMimeTypeTrader *self() {
        static KMimeTypeTrader s;
        return &s;
    }
    KService::List query(const QString &, const QString & = QString(), const QString & = QString()) const { return {}; }
    KService::Ptr preferredService(const QString &, const QString & = QString()) const { return KService::Ptr(); }
    template <typename T>
    T *createPartInstanceFromQuery(const QString &, QWidget * = nullptr, QObject * = nullptr, const QString & = QString(), const QVariantList & = {}, QString * = nullptr) const {
        return nullptr;
    }
};

#endif
