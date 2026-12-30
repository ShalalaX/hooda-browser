#ifndef NEONEXUS_COMPAT_KLOCALIZEDSTRING_H
#define NEONEXUS_COMPAT_KLOCALIZEDSTRING_H

#include <QString>
#include <QByteArray>

#ifndef I18N_NOOP
#define I18N_NOOP(x) x
#endif
#ifndef I18NC_NOOP
#define I18NC_NOOP(c, x) x
#endif

namespace NeoNexusCompat {
inline QString applyArg(QString s, const QString &a) { return s.arg(a); }
inline QString applyArg(QString s, const char *a) { return s.arg(QString::fromUtf8(a ? a : "")); }
inline QString applyArg(QString s, const QByteArray &a) { return s.arg(QString::fromUtf8(a)); }
inline QString applyArg(QString s, QChar a) { return s.arg(a); }
inline QString applyArg(QString s, char a) { return s.arg(QChar::fromLatin1(a)); }
template <typename T>
inline QString applyArg(QString s, const T &a) { return s.arg(a); }

inline QString formatArgs(QString s) { return s; }
template <typename T, typename... Rest>
inline QString formatArgs(QString s, const T &first, const Rest &...rest) {
    return formatArgs(applyArg(std::move(s), first), rest...);
}
} // namespace NeoNexusCompat

class KLocalizedString {
public:
    KLocalizedString() = default;
    explicit KLocalizedString(const QString &text) : m_text(text) {}
    explicit KLocalizedString(const char *text) : m_text(QString::fromUtf8(text ? text : "")) {}

    QString toString() const { return m_text; }
    QString toString(const QStringList &) const { return m_text; }
    bool isEmpty() const { return m_text.isEmpty(); }

    template <typename T>
    KLocalizedString subs(const T &a, int = 0, QChar = QLatin1Char(' ')) const {
        return KLocalizedString(NeoNexusCompat::applyArg(m_text, a));
    }

    static QString removeAcceleratorMarker(const QString &label) {
        QString out = label;
        out.remove(QLatin1Char('&'));
        return out;
    }

private:
    QString m_text;
};

inline KLocalizedString ki18n(const char *text) { return KLocalizedString(text); }
inline KLocalizedString ki18nc(const char *, const char *text) { return KLocalizedString(text); }
inline KLocalizedString ki18np(const char *sing, const char *) { return KLocalizedString(sing); }
inline KLocalizedString ki18ncp(const char *, const char *sing, const char *) { return KLocalizedString(sing); }

template <typename... Args>
inline QString i18n(const char *text, const Args &...args) {
    return NeoNexusCompat::formatArgs(QString::fromUtf8(text ? text : ""), args...);
}

template <typename... Args>
inline QString i18nc(const char *, const char *text, const Args &...args) {
    return NeoNexusCompat::formatArgs(QString::fromUtf8(text ? text : ""), args...);
}

template <typename... Args>
inline QString i18np(const char *sing, const char *plur, int n, const Args &...args) {
    const char *chosen = (n == 1) ? sing : plur;
    return NeoNexusCompat::formatArgs(QString::fromUtf8(chosen ? chosen : ""), n, args...);
}

template <typename... Args>
inline QString i18ncp(const char *, const char *sing, const char *plur, int n, const Args &...args) {
    return i18np(sing, plur, n, args...);
}

#endif // NEONEXUS_COMPAT_KLOCALIZEDSTRING_H
