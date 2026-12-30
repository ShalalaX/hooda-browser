#ifndef NEONEXUS_COMPAT_KSERVICETYPETRADER_H
#define NEONEXUS_COMPAT_KSERVICETYPETRADER_H

#include "kservice.h"

class KServiceTypeTrader {
public:
    static KServiceTypeTrader *self() {
        static KServiceTypeTrader s;
        return &s;
    }
    KService::List query(const QString &, const QString & = QString()) const { return {}; }
    KService::List defaultOffers(const QString &, const QString & = QString()) const { return {}; }
    KService::Ptr preferredService(const QString &) const { return KService::Ptr(); }
};

#endif
