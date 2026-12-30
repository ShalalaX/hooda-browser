#ifndef NEONEXUS_COMPAT_KWALLET_H
#define NEONEXUS_COMPAT_KWALLET_H

#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QWidget>

namespace KWallet {
class Wallet : public QObject {
    Q_OBJECT
public:
    enum OpenType { Synchronous = 0, Asynchronous = 1, Path = 2 };
    explicit Wallet(QObject *parent = nullptr) : QObject(parent) {}
    static Wallet *openWallet(const QString &, WId, OpenType = Synchronous) { return nullptr; }
    static QString NetworkWallet() { return QStringLiteral("neonexus"); }
    static QString FormDataFolder() { return QStringLiteral("Form Data"); }
    static bool isEnabled() { return false; }
    static bool folderDoesNotExist(const QString &, const QString &) { return true; }
    static bool keyDoesNotExist(const QString &, const QString &, const QString &) { return true; }
    bool isOpen() const { return false; }
    bool hasFolder(const QString &) { return false; }
    bool createFolder(const QString &) { return false; }
    bool setFolder(const QString &) { return false; }
    int readMap(const QString &, QMap<QString, QString> &) { return -1; }
    int writeMap(const QString &, const QMap<QString, QString> &) { return -1; }
    int removeEntry(const QString &) { return -1; }
    bool hasEntry(const QString &) { return false; }
Q_SIGNALS:
    void walletOpened(bool success);
    void walletClosed();
};
} // namespace KWallet

#endif
