#pragma once

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

class AppState;
class QFrame;
class QLabel;
class QPushButton;

// Dial on the scanning page: tick ring filling with progress, a rotating sweep
// and the percentage in the middle.
class ScanDial : public QWidget {
    Q_OBJECT
public:
    explicit ScanDial(QWidget* parent = nullptr);
    void setProgress(double fraction);   // < 0: unknown
    void setTexts(const QString& label, const QString& big, const QString& bigSuffix,
                  const QString& sub);
    void setAnimating(bool on);
    QSize sizeHint() const override { return {500, 500}; }
    QSize minimumSizeHint() const override { return {200, 200}; }
    bool hasHeightForWidth() const override { return false; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    double m_progress = -1;
    QString m_label, m_big, m_bigSuffix, m_sub;
    QTimer m_anim;
    QElapsedTimer m_clock;
};

// Thin progress line under the toolbar; slides when progress is unknown.
class ProgressLine : public QWidget {
    Q_OBJECT
public:
    explicit ProgressLine(QWidget* parent = nullptr);
    void setProgress(double fraction);   // < 0: unknown
    void setAnimating(bool on);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    double m_progress = -1;
    QTimer m_anim;
    QElapsedTimer m_clock;
};

// Pulsing dot beside "Scanning …".
class PulseDot : public QWidget {
    Q_OBJECT
public:
    explicit PulseDot(QWidget* parent = nullptr);
    void setAnimating(bool on);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QTimer m_anim;
    QElapsedTimer m_clock;
};

class ScanPage : public QWidget {
    Q_OBJECT

public:
    explicit ScanPage(AppState* state, QWidget* parent = nullptr);

    // The bar along the top; the main window fits it to the title bar.
    QFrame* toolbar() const { return m_toolbar; }

    void updateFromState();

protected:
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;
    void resizeEvent(QResizeEvent*) override;

private:
    QFrame* m_toolbar;
    void updatePathText();

    AppState* m_state;
    QTimer m_tick;
    PulseDot* m_pulse;
    QLabel* m_title;
    QPushButton* m_cancelBtn;
    ProgressLine* m_line;
    ScanDial* m_dial;
    QLabel* m_path;
    QString m_fullPath;
    QLabel* m_statCaption[4];
    QLabel* m_statValue[4];
};
