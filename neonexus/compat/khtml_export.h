#ifndef NEONEXUS_COMPAT_KHTML_EXPORT_H
#define NEONEXUS_COMPAT_KHTML_EXPORT_H

#define KHTML_EXPORT __attribute__((visibility("default")))
#define KHTML_NO_EXPORT __attribute__((visibility("hidden")))
#define KHTML_DEPRECATED
#define KHTML_DEPRECATED_EXPORT KHTML_EXPORT

#endif
