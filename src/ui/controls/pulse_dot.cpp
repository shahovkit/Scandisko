#include "ui/controls/pulse_dot.h"
#include "ui/style/theme.h"
#include <QPainter>
#include <cmath>

namespace {

constexpr double Pi = 3.14159265358979323846;

} // namespace

PulseDot::PulseDot(QWidget* parent) : QWidget(parent) {
    setFixedSize(7, 7);
    m_clock.start();
}

void PulseDot::setAnimating(bool on) {
    if (m_animating == on) return;
    m_animating = on;
    update();
}

void PulseDot::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double t = std::fmod(m_clock.elapsed() / 1600.0, 1.0);
    const double opacity = 0.35 + 0.65 * (0.5 + 0.5 * std::cos(t * 2 * Pi));
    p.setOpacity(m_animating ? opacity : 1.0);
    p.setPen(Qt::NoPen);
    p.setBrush(Theme::Accent);
    p.drawEllipse(rect());
}
