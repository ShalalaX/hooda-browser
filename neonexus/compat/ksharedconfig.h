#ifndef NEONEXUS_COMPAT_KSHAREDCONFIG_H
#define NEONEXUS_COMPAT_KSHAREDCONFIG_H

#include "kconfig.h"
#include <QSharedPointer>

class KSharedConfig : public KConfig {
public:
    using Ptr = QSharedPointer<KSharedConfig>;

    explicit KSharedConfig(const QString &file = QString(),
                           OpenFlags mode = FullConfig,
                           QStandardPaths::StandardLocation resType = QStandardPaths::GenericConfigLocation)
        : KConfig(file, mode, resType) {}

    static Ptr openConfig(const QString &fileName = QString(),
                          OpenFlags mode = FullConfig,
                          QStandardPaths::StandardLocation resType = QStandardPaths::GenericConfigLocation) {
        return Ptr::create(fileName, mode, resType);
    }
};

using KSharedConfigPtr = KSharedConfig::Ptr;

#endif // NEONEXUS_COMPAT_KSHAREDCONFIG_H
