#ifndef NEONEXUS_COMPAT_KNOTIFICATION_H
#define NEONEXUS_COMPAT_KNOTIFICATION_H

#include <QObject>
#include <QString>
#include <QWidget>

class KNotification : public QObject {
    Q_OBJECT
public:
    enum StandardEvent { Notification = 0, Warning, Error, Catastrophe };
    static void event(const QString &, const QString & = QString(), const QPixmap & = QPixmap(), QWidget * = nullptr) {}
    static void event(StandardEvent, const QString & = QString(), const QPixmap & = QPixmap(), QWidget * = nullptr) {}
    static void beep(const QString & = QString(), QWidget * = nullptr) {}
};

#endif
