#ifndef NEONEXUS_COMPAT_SONNET_H
#define NEONEXUS_COMPAT_SONNET_H

#include <QDialog>
#include <QObject>
#include <QString>
#include <QStringList>

namespace Sonnet {
class BackgroundChecker : public QObject {
    Q_OBJECT
public:
    explicit BackgroundChecker(QObject *parent = nullptr) : QObject(parent) {}
    void setText(const QString &) {}
    void start() { Q_EMIT done(); }
    void stop() {}
    void continueChecking() {}
    QStringList suggest(const QString &) const { return {}; }
    bool checkWord(const QString &) { return true; }
    void addWordToPersonal(const QString &) {}
    void addWordToSession(const QString &) {}
    void changeLanguage(const QString &) {}
    QString currentContext() const { return QString(); }
Q_SIGNALS:
    void misspelling(const QString &word, int start);
    void done();
};

class Dialog : public QDialog {
    Q_OBJECT
public:
    Dialog(BackgroundChecker *, QWidget *parent = nullptr) : QDialog(parent) {}
    void setBuffer(const QString &) {}
    QString buffer() const { return QString(); }
    void show() {}
Q_SIGNALS:
    void done(const QString &newBuffer);
    void replace(const QString &oldWord, int start, const QString &newWord);
    void misspelling(const QString &word, int start);
    void cancel();
    void stop();
};
} // namespace Sonnet

#endif
