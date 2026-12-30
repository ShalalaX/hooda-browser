#ifndef NEONEXUS_COMPAT_KTEXTEDIT_H
#define NEONEXUS_COMPAT_KTEXTEDIT_H

#include <QTextEdit>
#include <QComboBox>
#include <QLabel>

class KTextEdit : public QTextEdit {
    Q_OBJECT
public:
    explicit KTextEdit(QWidget *parent = nullptr) : QTextEdit(parent) {}
    explicit KTextEdit(const QString &text, QWidget *parent = nullptr) : QTextEdit(text, parent) {}
    void setCheckSpellingEnabled(bool) {}
    bool checkSpellingEnabled() const { return false; }
    void setSpellCheckingLanguage(const QString &) {}
    QString spellCheckingLanguage() const { return QString(); }
    void showTabAction(bool) {}
    void showAutoCorrectButton(bool) {}
    void checkSpelling() {}
    void highlightWord(int, int) {}
    void replace() {}
};

class KHistoryComboBox : public QComboBox {
    Q_OBJECT
public:
    explicit KHistoryComboBox(QWidget *parent = nullptr) : QComboBox(parent) { setEditable(true); }
    explicit KHistoryComboBox(bool, QWidget *parent = nullptr) : QComboBox(parent) { setEditable(true); }
    void addToHistory(const QString &item) {
        if (findText(item) < 0) insertItem(0, item);
    }
    void setHistoryItems(const QStringList &items, bool = false) { clear(); addItems(items); }
    void clearHistory() { clear(); }
    QStringList historyItems() const {
        QStringList out;
        for (int i = 0; i < count(); ++i) out.append(itemText(i));
        return out;
    }
    void setTrapReturnKey(bool) {}
    void setCompletionObject(void *, bool = true) {}
Q_SIGNALS:
    void returnPressed();
};

class KSqueezedTextLabel : public QLabel {
    Q_OBJECT
public:
    explicit KSqueezedTextLabel(QWidget *parent = nullptr) : QLabel(parent) {}
    explicit KSqueezedTextLabel(const QString &text, QWidget *parent = nullptr) : QLabel(text, parent) {}
};

#endif
