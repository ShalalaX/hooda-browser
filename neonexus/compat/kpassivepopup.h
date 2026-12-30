#ifndef NEONEXUS_COMPAT_KPASSIVEPOPUP_H
#define NEONEXUS_COMPAT_KPASSIVEPOPUP_H
#include <QFrame>
#include <QString>
#include <QWidget>
class KPassivePopup : public QFrame {
    Q_OBJECT
public:
    explicit KPassivePopup(QWidget *parent = nullptr) : QFrame(parent) {}
    static KPassivePopup *message(const QString &, const QString &, QWidget * = nullptr) { return nullptr; }
    static KPassivePopup *message(const QString &, const QString &, const QPixmap &, QWidget * = nullptr) { return nullptr; }
    static KPassivePopup *message(const QString &, QWidget * = nullptr) { return nullptr; }
};
#endif
