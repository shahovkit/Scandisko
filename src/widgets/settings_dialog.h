#pragma once

#include <QDialog>

class AppState;
class QRadioButton;
class QLabel;
class QPushButton;
class QCheckBox;

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(AppState* state, QWidget* parent = nullptr);

private slots:
    void onStateChanged();
    void onLanguageChanged();

private:
    void updateTexts();
    void updateSelection();

    AppState* m_state;

    QRadioButton* m_langEn;
    QRadioButton* m_langRu;

    QLabel* m_langLabel;
    QLabel* m_chartLabel;
    QCheckBox* m_chartLabels;
    QLabel* m_scanLabel;
    QCheckBox* m_scanMusic;
#ifdef SCANDISKO_DEV_TOOLS
    QCheckBox* m_endlessScan;
#endif
    QPushButton* m_closeBtn;
};
