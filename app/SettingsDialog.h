#ifndef NEONEXUS_SETTINGSDIALOG_H
#define NEONEXUS_SETTINGSDIALOG_H

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QSpinBox;

namespace NeoNexus {

class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget *parent = nullptr);

private Q_SLOTS:
    void onSave();
    void updateFieldStates();

private:
    QComboBox *m_homeMode = nullptr;
    QLineEdit *m_homeCustom = nullptr;
    QComboBox *m_newTabMode = nullptr;
    QLineEdit *m_newTabCustom = nullptr;
    QComboBox *m_searchEngine = nullptr;
    QLineEdit *m_searchCustom = nullptr;
    QCheckBox *m_jsEnabled = nullptr;
    QCheckBox *m_autoLoadImages = nullptr;
    QSpinBox *m_defaultZoom = nullptr;
};

} // namespace NeoNexus

#endif // NEONEXUS_SETTINGSDIALOG_H
