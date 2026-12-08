#pragma once

#include <QElapsedTimer>
#include <QWidget>

// Pulsing dot beside "Scanning …".
class PulseDot : public QWidget {
    Q_OBJECT
public:
    explicit PulseDot(QWidget* parent = nullptr);
    // Pulsing: repainted on the dial's frames (ScanDial::frame).
    void setAnimating(bool on);
    bool animating() const { return m_animating; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    bool m_animating = false;
    QElapsedTimer m_clock;
};
