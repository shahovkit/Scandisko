#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QImage>
#include <QTimer>
#include <QVector>
#include <QWidget>
#include "charts/disco_ball_mirrors.h"
#include "platform/frame_timer.h"
#include "platform/scan_music.h"

class AppState;
struct RayKey;
class QFrame;
class QLabel;
class QPushButton;
class QVBoxLayout;

// Scanning dial with a rotating mirrored ball and progress ticks. Around the
// ball, rays light up sunburst blocks in time with the scan music (at random
// when there is no music).
class ScanDial : public QWidget {
    Q_OBJECT
public:
    explicit ScanDial(QWidget* parent = nullptr);
    void setMusic(const ScanMusic* music) { m_music = music; }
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
    // A ray drawn once at full strength into one image, its layers stacked:
    // beam and glow, block, the block's whitening, rim. Drawn back with the
    // ray's brightness as opacity (the whitening with its square, added), it
    // looks the same as the ray drawn afresh, for a fraction of the cost.
    struct RaySprite {
        QImage image;                    // device pixels
        QRect glow, fill, light, rim;    // its layers; rim empty if none
        QPoint glowAt, blockAt;          // where they go, device pixels from the dial's own
    };
    // A sunburst block that lights up briefly, as if a ray from the ball hit it.
    struct Flash {
        int ring;
        double start, sweep;   // radians, 0 = 12 o'clock, clockwise
        QColor color;
        double born, life;     // animation seconds
        double gain;           // peak brightness, 0..1
        double rise = 0.12;    // share of the life spent lighting up
        RaySprite sprite;      // made when there is time; drawn afresh until then
        QRect area;            // what it covers, beam to glow (dial pixels); empty until known
    };
    // One frame: new rays, then a repaint of only what moves.
    void tick();
    QRect flashArea(Flash& f, QPointF c, double s) const;
    void spawnFlashes(double now);
    void spawnAtRandom(double now);
    void spawnToMusic(double now, double beats);
    void playKey(const RayKey& key, double at);
    // angle < 0: a free random spot; otherwise the spot, relighting any ray
    // already there. rise: see Flash. clearPath: keep off every ray still
    // showing, on any ring, so no beam crosses another.
    bool addFlash(int ring, double born, double life, double gain, double carryOn,
                  double angle = -1, double rise = 0.12, bool clearPath = false);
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
    QVector<Flash> m_flashes;
    double m_nextFlash = 0;

    const ScanMusic* m_music = nullptr;
    // Playing the ray timeline (RayKeys).
    int m_nextKey = 0;            // the next key to schedule
    double m_scheduledUntil = 0;  // track seconds scheduled so far
    // TEMPORARY: frame timing for the ray tuner.
    double m_lastFrame = 0, m_gapSum = 0, m_gapWorst = 0;
    int m_gapCount = 0;
};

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
    QFrame* m_toolbar;
    void updatePathText();
    void placeDial();
    // Plays the music while a scan runs, if it is switched on; the dial
    // follows it then, and sparkles at random otherwise.
    void syncMusic();

    AppState* m_state;
    QTimer m_tick;
    PulseDot* m_pulse;
    QLabel* m_title;
    QPushButton* m_cancelBtn;
    ProgressLine* m_line;
    ScanDial* m_dial;
    QVBoxLayout* m_dialBox;   // the dial's margins: where the results chart will be
    QLabel* m_scanStatus;
    QLabel* m_path;
    QString m_fullPath;
    QLabel* m_statCaption[4];
    QLabel* m_statValue[4];
    ScanMusic m_music;
};
