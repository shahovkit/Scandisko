#pragma once

#include <QWidget>
#include "models/scan_tree.h"

class AppState;
class SunburstWidget;
class DrivesWidget;
class QPushButton;
class QLabel;

class ChartArea : public QWidget {
    Q_OBJECT

public:
    explicit ChartArea(AppState* state, QWidget* parent = nullptr);

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;

private slots:
    void onStateChanged();
    void onLanguageChanged();

private:
    void updateChart();
    void updateTexts();
    void confirmAndDelete(NodeIndex idx);
    void setPathText(const QString& text);
    void updatePathElision();

    AppState* m_state;
    QWidget* m_navBar;
    SunburstWidget* m_sunburstWidget;
    DrivesWidget* m_drivesWidget;
    QPushButton* m_backBtn;
    QPushButton* m_resetBtn;
    QLabel* m_pathLabel;
    QLabel* m_statusLabel;
    QString m_fullPathText;
};
