#ifndef NEONEXUS_COMPAT_KREPLACE_H
#define NEONEXUS_COMPAT_KREPLACE_H
#include "kfind.h"
#include "kfinddialog.h"
class KReplace : public KFind {
    Q_OBJECT
public:
    KReplace(const QString &pattern, const QString &replacement, long options, QWidget *parent = nullptr)
        : KFind(pattern, options, parent), m_replacement(replacement) {}
    KReplace(const QString &pattern, const QString &replacement, long options, QWidget *parent, QWidget *)
        : KFind(pattern, options, parent), m_replacement(replacement) {}
    int numReplacements() const { return 0; }
    QString replacement() const { return m_replacement; }
    Result replace() { return NoMatch; }
    void displayFinalDialog() const {}
Q_SIGNALS:
    void replace(const QString &text, int replacementIndex, int replacedLength, int matchedLength);
private:
    QString m_replacement;
};
class KReplaceDialog : public KFindDialog {
    Q_OBJECT
public:
    explicit KReplaceDialog(QWidget *parent = nullptr, long options = 0, const QStringList & = {}, const QStringList & = {}, bool = false)
        : KFindDialog(parent, options) {}
    QString replacement() const { return m_replacement; }
    QStringList replacementHistory() const { return {}; }
    void setReplacementHistory(const QStringList &) {}
private:
    QString m_replacement;
};
#endif
