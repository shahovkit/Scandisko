#pragma once

#include <QDialog>

class AppState;
class QRadioButton;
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
    QRadioButton* m_colorCategory;
    QRadioButton* m_colorSize;
    QRadioButton* m_colorRandom;
    QCheckBox* m_devModeCheck;

    class QLabel* m_titleLabel;
    class QLabel* m_langLabel;
    class QLabel* m_colorLabel;
    class QLabel* m_devModeDesc;
};
