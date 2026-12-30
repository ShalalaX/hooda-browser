#ifndef NEONEXUS_COMPAT_KFIND_H
#define NEONEXUS_COMPAT_KFIND_H

#include <QObject>
#include <QString>
#include <QWidget>

class KFind : public QObject {
    Q_OBJECT
public:
    enum Options {
        WholeWordsOnly = 1,
        FromCursor = 2,
        SelectedText = 4,
        CaseSensitive = 8,
        FindBackwards = 16,
        RegularExpression = 32,
        FindIncremental = 64,
        MinimumUserOption = 65536
    };
    enum Result { NoMatch, Match };

    KFind(const QString &pattern, long options, QWidget *parent = nullptr)
        : QObject(parent), m_pattern(pattern), m_options(options) {}
    KFind(const QString &pattern, long options, QWidget *parent, QWidget *)
        : QObject(parent), m_pattern(pattern), m_options(options) {}

    QString pattern() const { return m_pattern; }
    void setPattern(const QString &p) { m_pattern = p; }
    long options() const { return m_options; }
    void setOptions(long o) { m_options = o; }
    void setData(const QString &data, int startPos = -1) { m_data = data; m_pos = startPos; }
    void setData(int, const QString &data, int startPos = -1) { m_data = data; m_pos = startPos; }
    bool needData() const { return m_data.isEmpty(); }
    Result find() { return NoMatch; }
    void resetCounts() { m_matches = 0; }
    int numMatches() const { return m_matches; }
    bool shouldRestart(bool = false, bool = true) const { return false; }
    void displayFinalDialog() const {}
    void closeFindNextDialog() {}

    static int find(const QString &text, const QString &pattern, int index, long options, int *matchedLength) {
        Qt::CaseSensitivity cs = (options & CaseSensitive) ? Qt::CaseSensitive : Qt::CaseInsensitive;
        int idx = (options & FindBackwards) ? text.lastIndexOf(pattern, index, cs) : text.indexOf(pattern, index, cs);
        if (matchedLength) *matchedLength = (idx >= 0) ? pattern.length() : 0;
        return idx;
    }

Q_SIGNALS:
    void highlight(const QString &text, int matchingIndex, int matchedLength);
    void highlight(int id, int matchingIndex, int matchedLength);
    void findNext();
    void optionsChanged();
    void dialogClosed();

private:
    QString m_pattern;
    QString m_data;
    long m_options = 0;
    int m_pos = -1;
    int m_matches = 0;
};

#endif
