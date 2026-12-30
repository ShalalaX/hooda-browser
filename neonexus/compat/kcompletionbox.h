#ifndef NEONEXUS_COMPAT_KCOMPLETIONBOX_H
#define NEONEXUS_COMPAT_KCOMPLETIONBOX_H

#include <QListWidget>

class KCompletionBox : public QListWidget {
    Q_OBJECT
public:
    explicit KCompletionBox(QWidget *parent = nullptr) : QListWidget(parent) {
        setWindowFlags(Qt::Popup | Qt::FramelessWindowHint);
        hide();
    }
    void setItems(const QStringList &items) { clear(); addItems(items); }
    QStringList items() const {
        QStringList out;
        for (int i = 0; i < count(); ++i) out.append(item(i)->text());
        return out;
    }
    void setActivateOnSelect(bool) {}
    void setTabHandling(bool) {}
    void popup() {}
    void sizeAndPosition() {}
    virtual QPoint globalPositionHint() const { return QPoint(); }
Q_SIGNALS:
    void activated(const QString &);
    void userCancelled(const QString &);
};

#endif
