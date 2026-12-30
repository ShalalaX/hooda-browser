#ifndef NEONEXUS_COMPAT_KFINDDIALOG_H
#define NEONEXUS_COMPAT_KFINDDIALOG_H

#include "kfind.h"
#include <QDialog>
#include <QStringList>

class KFindDialog : public QDialog {
    Q_OBJECT
public:
    explicit KFindDialog(QWidget *parent = nullptr, long options = 0, const QStringList & = {}, bool = false, bool = false)
        : QDialog(parent), m_options(options) {}
    QString pattern() const { return m_pattern; }
    void setPattern(const QString &p) { m_pattern = p; }
    long options() const { return m_options; }
    void setOptions(long o) { m_options = o; }
    QStringList findHistory() const { return m_history; }
    void setFindHistory(const QStringList &h) { m_history = h; }
    void setHasSelection(bool) {}
    void setHasCursor(bool) {}
    void setSupportsBackwardsFind(bool) {}
    void setSupportsCaseSensitiveFind(bool) {}
    void setSupportsWholeWordsFind(bool) {}
    void setSupportsRegularExpressionFind(bool) {}
    QWidget *findExtension() const { return nullptr; }

private:
    QString m_pattern;
    long m_options = 0;
    QStringList m_history;
};

#endif
