#ifndef NEONEXUS_COMPAT_KHTML_EXPORT_H
#define NEONEXUS_COMPAT_KHTML_EXPORT_H

#if defined(_WIN32) || defined(_WIN64)
#define KHTML_EXPORT
#define KHTML_NO_EXPORT
#else
#define KHTML_EXPORT __attribute__((visibility("default")))
#define KHTML_NO_EXPORT __attribute__((visibility("hidden")))
#endif
#define KHTML_DEPRECATED
#define KHTML_DEPRECATED_EXPORT KHTML_EXPORT

#endif
