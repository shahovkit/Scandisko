#pragma once

#include <QElapsedTimer>
#include <QWidget>

// Thin progress line under the toolbar; slides when progress is unknown.
class ProgressLine : public QWidget {
    Q_OBJECT
public:
    explicit ProgressLine(QWidget* parent = nullptr);
    void setProgress(double fraction);   // < 0: unknown
    // Sliding: repainted on the dial's frames (ScanDial::frame).
    void setAnimating(bool on);
    bool animating() const { return m_animating; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    double m_progress = -1;
    bool m_animating = false;
    QElapsedTimer m_clock;
};
