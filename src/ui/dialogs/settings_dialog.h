#pragma once

#include <QDialog>

class AppState;
class QRadioButton;
class QLabel;
class QPushButton;
class QCheckBox;
class QVBoxLayout;

class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(AppState* state, QWidget* parent = nullptr);

private slots:
    void onStateChanged();
    void onLanguageChanged();

private:
    void addAboutSection(QVBoxLayout* layout);
    void updateTexts();
    void updateSelection();

    AppState* m_state;

    QRadioButton* m_langEn;
    QRadioButton* m_langRu;

    QLabel* m_langLabel;
    QLabel* m_chartLabel;
    QCheckBox* m_chartLabels;
#ifdef SCANDISKO_DEV_TOOLS
    QLabel* m_scanLabel;
    QCheckBox* m_endlessScan;
#endif
    QLabel* m_aboutLabel = nullptr;
    QLabel* m_versionLabel = nullptr;
    QLabel* m_copyrightLabel = nullptr;
    QPushButton* m_licensesBtn = nullptr;
    QPushButton* m_closeBtn;
};
