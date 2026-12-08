#pragma once

#include "audio/scan_music.h"
#include "ui/chart/scan_dial.h"
#include <QString>
#include <QTimer>
#include <QWidget>

class AppState;
class ProgressLine;
class PulseDot;
class QFrame;
class QLabel;
class QPushButton;
class QVBoxLayout;

// The page shown while a scan runs: the dial where the results chart will
// be, with the status, the current path and the counts over its foot.
class ScanPage : public QWidget {
    Q_OBJECT

public:
    explicit ScanPage(AppState* state, QWidget* parent = nullptr);
    ~ScanPage() override;

    // The bar along the top; the main window fits it to the title bar.
    QFrame* toolbar() const { return m_toolbar; }

    void updateFromState();
    double animationSeconds() const { return m_dial->animationSeconds(); }

protected:
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;
    void resizeEvent(QResizeEvent*) override;

private:
    QFrame* buildToolbar();
    // The readouts under the dial: status, path and stats.
    QWidget* buildReadouts();
    QFrame* buildStats();
    void updatePathText();
    void placeDial();
    // Plays the music while a scan runs, if it is switched on; the dial
    // follows it then, and sparkles at random otherwise.
    void syncMusic();

    AppState* m_state;
    QFrame* m_toolbar = nullptr;
    QTimer m_tick;
    PulseDot* m_pulse = nullptr;
    QLabel* m_title = nullptr;
    QPushButton* m_cancelBtn = nullptr;
    ProgressLine* m_line = nullptr;
    ScanDial* m_dial = nullptr;
    QVBoxLayout* m_dialBox = nullptr;   // the dial's margins: where the results chart will be
    QLabel* m_scanStatus = nullptr;
    QLabel* m_path = nullptr;
    QString m_fullPath;
    QLabel* m_statCaption[4] = {};
    QLabel* m_statValue[4] = {};
    ScanMusic m_music;
};
