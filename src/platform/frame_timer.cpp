#include "frame_timer.h"

#ifdef Q_OS_WIN
#include <QWinEventNotifier>
#include <windows.h>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
#endif

FrameTimer::FrameTimer(int intervalMs, QObject* parent) : QObject(parent), m_interval(intervalMs) {
#ifdef Q_OS_WIN
    // Auto-reset: each tick is taken by the wait that sees it, so ticks
    // missed while the GUI thread was busy collapse into one.
    m_handle = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                      TIMER_ALL_ACCESS);
    if (m_handle) {
        m_notifier = new QWinEventNotifier(m_handle, this);
        m_notifier->setEnabled(false);
        connect(m_notifier, &QWinEventNotifier::activated, this, &FrameTimer::timeout);
        return;
    }
#endif
    m_fallback.setInterval(intervalMs);
    m_fallback.setTimerType(Qt::PreciseTimer);
    connect(&m_fallback, &QTimer::timeout, this, &FrameTimer::timeout);
}

FrameTimer::~FrameTimer() {
    stop();
#ifdef Q_OS_WIN
    if (m_handle) {
        delete m_notifier;   // stops waiting on the handle before it is closed
        CloseHandle(m_handle);
    }
#endif
}

void FrameTimer::start() {
    if (m_active) return;
    m_active = true;
#ifdef Q_OS_WIN
    if (m_handle) {
        LARGE_INTEGER due;
        due.QuadPart = -10'000LL * m_interval;   // relative, in 100 ns units
        if (SetWaitableTimer(m_handle, &due, m_interval, nullptr, nullptr, FALSE)) {
            m_notifier->setEnabled(true);
            return;
        }
        // Couldn't arm it: tick the ordinary way from now on.
        delete m_notifier;
        m_notifier = nullptr;
        CloseHandle(m_handle);
        m_handle = nullptr;
        m_fallback.setInterval(m_interval);
        m_fallback.setTimerType(Qt::PreciseTimer);
        connect(&m_fallback, &QTimer::timeout, this, &FrameTimer::timeout);
    }
#endif
    m_fallback.start();
}

void FrameTimer::stop() {
    if (!m_active) return;
    m_active = false;
#ifdef Q_OS_WIN
    if (m_handle) {
        CancelWaitableTimer(m_handle);
        m_notifier->setEnabled(false);
        return;
    }
#endif
    m_fallback.stop();
}
