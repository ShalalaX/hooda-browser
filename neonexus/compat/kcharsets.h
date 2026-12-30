#ifndef NEONEXUS_COMPAT_KCHARSETS_H
#define NEONEXUS_COMPAT_KCHARSETS_H

#include <QString>
#include <QStringList>
#include <QTextCodec>

class KCharsets {
public:
    static KCharsets *charsets() {
        static KCharsets instance;
        return &instance;
    }

    QTextCodec *codecForName(const QString &name) const {
        if (name.isEmpty()) return QTextCodec::codecForName("UTF-8");
        QTextCodec *c = QTextCodec::codecForName(name.toLatin1());
        return c ? c : QTextCodec::codecForName("UTF-8");
    }

    QTextCodec *codecForName(const QString &name, bool &ok) const {
        QTextCodec *c = QTextCodec::codecForName(name.toLatin1());
        ok = (c != nullptr);
        return c ? c : QTextCodec::codecForName("UTF-8");
    }

    QString descriptionForEncoding(const QString &encoding) const { return encoding; }
    QString encodingForName(const QString &descriptiveName) const { return descriptiveName; }
    QStringList availableEncodingNames() const {
        QStringList out;
        for (const QByteArray &b : QTextCodec::availableCodecs()) {
            out.append(QString::fromLatin1(b));
        }
        return out;
    }
    QStringList descriptiveEncodingNames() const { return availableEncodingNames(); }

    static QChar fromEntity(const QString &str, int *len = nullptr) {
        if (len) *len = 0;
        if (str == QLatin1String("amp")) return QLatin1Char('&');
        if (str == QLatin1String("lt")) return QLatin1Char('<');
        if (str == QLatin1String("gt")) return QLatin1Char('>');
        if (str == QLatin1String("quot")) return QLatin1Char('"');
        if (str == QLatin1String("nbsp")) return QChar(0x00A0);
        return QChar();
    }

    static QString resolveEntities(const QString &text) {
        QString res = text;
        res.replace(QLatin1String("&amp;"), QLatin1String("&"));
        res.replace(QLatin1String("&lt;"), QLatin1String("<"));
        res.replace(QLatin1String("&gt;"), QLatin1String(">"));
        res.replace(QLatin1String("&quot;"), QLatin1String("\""));
        return res;
    }
};

#endif // NEONEXUS_COMPAT_KCHARSETS_H
