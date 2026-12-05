#pragma once

#include <QObject>
#include <QTimer>

class QWinEventNotifier;

// A steady tick for animation frames.
//
// On Windows, a QTimer of 20 ms or less is a multimedia timer, which raises
// the system timer resolution to 1 ms while it runs and wakes the CPU about
// 1000 times a second (costly on a laptop battery); a coarser one ticks only
// every 15.6 ms, which makes frames uneven. This uses a high-resolution
// waitable timer instead (Windows 10 1803 and later): frames on time without
// changing the timer resolution. Elsewhere, and on older Windows, a QTimer.
//
// Ticks the GUI thread can't keep up with are dropped, not queued.
class FrameTimer : public QObject {
    Q_OBJECT
public:
    explicit FrameTimer(int intervalMs, QObject* parent = nullptr);
    ~FrameTimer() override;

    void start();
    void stop();
    bool isActive() const { return m_active; }

signals:
    void timeout();

private:
    int m_interval;
    bool m_active = false;
    QTimer m_fallback;
    void* m_handle = nullptr;   // the waitable timer (Windows)
    QWinEventNotifier* m_notifier = nullptr;
};
