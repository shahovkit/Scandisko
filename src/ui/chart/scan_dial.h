#pragma once

#include "platform/frame_timer.h"
#include "ui/chart/disco_ball_mirrors.h"
#include "ui/chart/ray_scheduler.h"
#include <QElapsedTimer>
#include <QImage>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QSize>
#include <QWidget>

class ScanMusic;

// Scanning dial with a rotating mirrored ball and progress ticks. Around the
// ball, rays light up sunburst blocks in time with the scan music (at random
// when there is no music; RayScheduler).
class ScanDial : public QWidget {
    Q_OBJECT
public:
    explicit ScanDial(QWidget* parent = nullptr);
    void setMusic(const ScanMusic* music) { m_rays.setMusic(music); }
    void setProgress(double fraction);   // < 0: unknown
    void setAnimating(bool on);
    double animationSeconds() const;
    QSize sizeHint() const override { return {500, 500}; }
    QSize minimumSizeHint() const override { return {200, 200}; }
    bool hasHeightForWidth() const override { return false; }

signals:
    // Each animation frame, for the page's other moving parts to keep step
    // (one timer, so the window repaints once a frame).
    void frame();

protected:
    void paintEvent(QPaintEvent*) override;

private:
    // One frame: new rays, then a repaint of only what moves.
    void tick();
    QRect flashArea(Flash& f, QPointF c, double s) const;
    // The page colour with the ticks, and the ball's glow, body and rim.
    void paintBackdrop(QPainter& p, QPointF c, double s);
    void paintBall(QPainter& p, QPointF c, double s, double now);
    void paintFlashes(QPainter& p, QPointF c, double s, double now);
    RaySprite makeRaySprite(const Flash& f, QPointF c, double s) const;
    void drawRaySprite(QPainter& p, const RaySprite& sprite, double env) const;
    // The images below are for this size, scale and pixel grid; drops them if not.
    void checkCaches(QPainter& p);
    // Draws a cached image 1:1 onto the device pixels.
    void blit(QPainter& p, QPoint at, const QImage& image) const;

    double m_progress = -1;
    // What doesn't move is drawn once into images (device pixels): the page
    // colour with the ticks, the ball's glow and body, and its rim.
    QImage m_backdrop, m_ballBase, m_ballRim;
    QPoint m_backdropAt, m_ballBaseAt, m_ballRimAt;
    DiscoBallMirrors m_mirrors;   // the ball's mirrors, coloured pixel by pixel
    QSize m_cacheSize;
    qreal m_cacheDpr = 0;
    QPointF m_gridOffset;   // where the dial falls between device pixels
    QRect m_painted;        // round the rays drawn last frame, to clear next frame
    QSize m_areaSize;       // the size the rays' areas are for
    FrameTimer m_anim{16};
    QElapsedTimer m_clock;
    qint64 m_elapsed = 0;
    RayScheduler m_rays;
};
