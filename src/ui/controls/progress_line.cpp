#include "ui/controls/progress_line.h"
#include "ui/style/theme.h"
#include <QPainter>
#include <QRect>
#include <algorithm>
#include <cmath>

ProgressLine::ProgressLine(QWidget* parent) : QWidget(parent) {
    setFixedHeight(2);
    m_clock.start();
}

void ProgressLine::setProgress(double fraction) {
    m_progress = fraction;
    update();
}

void ProgressLine::setAnimating(bool on) {
    m_animating = on;
}

void ProgressLine::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), Theme::ProgressTrack);
    if (m_progress >= 0) {
        const int w = static_cast<int>(width() * std::clamp(m_progress, 0.0, 1.0));
        p.fillRect(QRect(0, 0, w, height()), Theme::Accent);
    } else {
        const double t = std::fmod(m_clock.elapsed() / 1400.0, 1.0);
        const int segW = width() / 4;
        const int x = static_cast<int>((width() + segW) * t) - segW;
        p.fillRect(QRect(x, 0, segW, height()), Theme::Accent);
    }
}
