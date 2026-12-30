#ifndef NEONEXUS_COMPAT_KRANDOM_H
#define NEONEXUS_COMPAT_KRANDOM_H

#include <QRandomGenerator>
#include <QString>

namespace KRandom {
inline int random() { return static_cast<int>(QRandomGenerator::global()->generate() & 0x7fffffff); }
inline QString randomString(int length) {
    static const char chars[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    QString out;
    out.reserve(length);
    for (int i = 0; i < length; ++i) {
        out.append(QLatin1Char(chars[QRandomGenerator::global()->bounded(int(sizeof(chars) - 1))]));
    }
    return out;
}
} // namespace KRandom

#endif
