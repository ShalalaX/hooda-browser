#ifndef NEONEXUS_COMPAT_KCODECACTION_H
#define NEONEXUS_COMPAT_KCODECACTION_H

#include "ktoggleaction.h"
#include "kencodingprober.h"
#include <QTextCodec>

class KCodecAction : public KSelectAction {
    Q_OBJECT
public:
    explicit KCodecAction(QObject *parent = nullptr, bool = false) : KSelectAction(parent) {}
    explicit KCodecAction(const QString &text, QObject *parent = nullptr, bool = false) : KSelectAction(text, parent) {}
    KCodecAction(const QIcon &icon, const QString &text, QObject *parent = nullptr, bool = false) : KSelectAction(icon, text, parent) {}
    bool setCurrentCodec(const QString &name) { m_codec = name; return true; }
    bool setCurrentCodec(QTextCodec *c) { m_codec = c ? QString::fromLatin1(c->name()) : QString(); return true; }
    QTextCodec *currentCodec() const { return QTextCodec::codecForName(m_codec.toLatin1()); }
    QString currentCodecName() const { return m_codec; }
    void setCurrentAutoDetectScript(KEncodingProber::ProberType) {}
    void setCurrentProberType(KEncodingProber::ProberType) {}
    KEncodingProber::ProberType currentAutoDetectScript() const { return KEncodingProber::Universal; }
Q_SIGNALS:
    void triggered(QTextCodec *codec);
    void encodingProberTriggered(KEncodingProber::ProberType);
    void defaultItemTriggered();
private:
    QString m_codec = QStringLiteral("UTF-8");
};

#endif
