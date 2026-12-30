#ifndef NEONEXUS_COMPAT_KENCODINGPROBER_H
#define NEONEXUS_COMPAT_KENCODINGPROBER_H

#include <QByteArray>
#include <QString>

class KEncodingProber {
public:
    enum ProberState { FoundIt, NotMe, Probing };
    enum ProberType { None = 0, Universal, Arabic, Baltic, CentralEuropean, Cyrillic, Greek, Hebrew, Japanese, Turkish, WesternEuropean, ChineseSimplified, ChineseTraditional, Korean, Unicode, NorthernSaami, Other, SouthEasternEurope, Thai };

    explicit KEncodingProber(ProberType type = Universal) : m_type(type) {}
    void reset() { m_state = Probing; }
    ProberState feed(const QByteArray &) { m_state = FoundIt; return m_state; }
    ProberState feed(const char *, int) { m_state = FoundIt; return m_state; }
    ProberState state() const { return m_state; }
    QByteArray encoding() const { return QByteArrayLiteral("UTF-8"); }
    float confidence() const { return 1.0f; }
    ProberType proberType() const { return m_type; }
    void setProberType(ProberType t) { m_type = t; }
    static QString nameForProberType(ProberType) { return QStringLiteral("Universal"); }
    static ProberType proberTypeForName(const QString &) { return Universal; }

private:
    ProberType m_type = Universal;
    ProberState m_state = Probing;
};

#endif
