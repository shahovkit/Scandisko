#pragma once

#include <QWidget>

class AppState;
class SunburstWidget;
class DrivesWidget;
class QPushButton;
class QLabel;

class ChartArea : public QWidget {
    Q_OBJECT

public:
    explicit ChartArea(AppState* state, QWidget* parent = nullptr);

private slots:
    void onStateChanged();
    void onLanguageChanged();

private:
    void updateChart();
    void updateTexts();

    AppState* m_state;
    QWidget* m_navBar;
    SunburstWidget* m_sunburstWidget;
    DrivesWidget* m_drivesWidget;
    QPushButton* m_backBtn;
    QPushButton* m_resetBtn;
    QLabel* m_pathLabel;
    QLabel* m_statusLabel;
};
