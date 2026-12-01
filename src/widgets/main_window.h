#pragma once

#include <QMainWindow>

class AppState;
class ToolbarWidget;
class ProgressStrip;
class ChartArea;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(AppState* state, QWidget* parent = nullptr);

protected:
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    int minimumSquareSide() const;

    void openSettings();
    void applyTheme();

    AppState* m_state;
    ToolbarWidget* m_toolbar;
    ProgressStrip* m_progressStrip;
    ChartArea* m_chartArea;
};
