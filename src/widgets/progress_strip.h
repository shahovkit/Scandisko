#pragma once

#include <QWidget>
#include <QTimer>

class AppState;
class QProgressBar;
class QLabel;
class QVBoxLayout;

class ProgressStrip : public QWidget {
    Q_OBJECT

public:
    explicit ProgressStrip(AppState* state, QWidget* parent = nullptr);

private slots:
    void onStateChanged();
    void onTick();

private:
    void updateDisplay();

    AppState* m_state;
    QTimer m_timer;

    QVBoxLayout* m_layout;
    QProgressBar* m_progressBar;
    QLabel* m_statusLabel;
    QLabel* m_statsLabel;
    QLabel* m_pathLabel;
};
