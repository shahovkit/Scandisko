#pragma once

#include <QMainWindow>

class QPushButton;
class AppState;
class ToolbarWidget;
class ProgressStrip;
class ChartArea;
class DetailsPanel;
class SettingsDialog;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(AppState* state, QWidget* parent = nullptr);

private slots:
    void onStateChanged();
    void onThemeChanged();

private:
    void applyTheme();

    AppState* m_state;
    ToolbarWidget* m_toolbar;
    ProgressStrip* m_progressStrip;
    ChartArea* m_chartArea;
    QPushButton* m_togglePanelBtn;
    DetailsPanel* m_detailsPanel;
    SettingsDialog* m_settingsDialog;
    bool m_panelUserHidden = false;
};
