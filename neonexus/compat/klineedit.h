#ifndef NEONEXUS_COMPAT_KLINEEDIT_H
#define NEONEXUS_COMPAT_KLINEEDIT_H

#include <QLineEdit>
#include <QComboBox>
#include <QMenu>
#include <QStringList>
#include "kcompletionbox.h"

class KCompletion : public QObject {
    Q_OBJECT
public:
    enum CompletionMode { CompletionNone = 1, CompletionAuto = 2, CompletionMan = 3, CompletionShell = 4, CompletionPopup = 5, CompletionPopupAuto = 6 };
    explicit KCompletion(QObject *parent = nullptr) : QObject(parent) {}
    void setItems(const QStringList &items) { m_items = items; }
    QStringList items() const { return m_items; }
    void addItem(const QString &item) { if (!m_items.contains(item)) m_items.append(item); }
    void removeItem(const QString &item) { m_items.removeAll(item); }
    void clear() { m_items.clear(); }
    bool isEmpty() const { return m_items.isEmpty(); }
    void setOrder(int) {}
    enum CompOrder { Sorted, Insertion, Weighted };
private:
    QStringList m_items;
};

class KLineEdit : public QLineEdit {
    Q_OBJECT
public:
    explicit KLineEdit(QWidget *parent = nullptr) : QLineEdit(parent) {}
    explicit KLineEdit(const QString &string, QWidget *parent = nullptr) : QLineEdit(string, parent) {}
    void setTrapReturnKey(bool) {}
    void setClickMessage(const QString &msg) { setPlaceholderText(msg); }
    void setSqueezedTextEnabled(bool) {}
    void setCompletionMode(int) {}
    void setCompletionObject(void *, bool = true) {}
    KCompletion *completionObject(bool = true) { return &m_comp; }
    KCompletion *compObj() { return &m_comp; }
    void setUrlDropsEnabled(bool) {}
    void setContextMenuEnabled(bool) {}
    void setClearButtonShown(bool b) { setClearButtonEnabled(b); }
    QSize clearButtonUsedSize() const { return QSize(); }
    void setCompletionBox(KCompletionBox *box) { m_compBox = box; }
    KCompletionBox *completionBox(bool create = true) {
        if (!m_compBox && create) m_compBox = new KCompletionBox(this);
        return m_compBox;
    }
Q_SIGNALS:
    void returnPressed(const QString &text);
    void clearButtonClicked();
    void aboutToShowContextMenu(QMenu *contextMenu);
private:
    KCompletionBox *m_compBox = nullptr;
    KCompletion m_comp;
};

class KComboBox : public QComboBox {
    Q_OBJECT
public:
    explicit KComboBox(QWidget *parent = nullptr) : QComboBox(parent) {}
    explicit KComboBox(bool rw, QWidget *parent = nullptr) : QComboBox(parent) { setEditable(rw); }
    void setTrapReturnKey(bool) {}
    void setCompletionMode(int) {}
    void setCompletionObject(void *, bool = true) {}
};

#endif
