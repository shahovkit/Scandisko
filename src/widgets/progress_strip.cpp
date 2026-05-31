#include "progress_strip.h"
#include "state/app_state.h"
#include "charts/chart_colors.h"
#include "i18n/strings.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QProgressBar>
#include <QLabel>
#include <QDateTime>

ProgressStrip::ProgressStrip(AppState* state, QWidget* parent)
    : QWidget(parent), m_state(state)
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(12, 4, 12, 4);
    m_layout->setSpacing(4);

    m_progressBar = new QProgressBar;
    m_progressBar->setTextVisible(false);
    m_progressBar->setFixedHeight(4);
    m_layout->addWidget(m_progressBar);

    m_statusLabel = new QLabel;
    m_statusLabel->setStyleSheet("font-size: 12px;");
    m_layout->addWidget(m_statusLabel);

    m_statsLabel = new QLabel;
    m_statsLabel->setStyleSheet("font-size: 12px;");
    m_statsLabel->setWordWrap(true);
    m_layout->addWidget(m_statsLabel);

    m_pathLabel = new QLabel;
    m_pathLabel->setStyleSheet("font-size: 11px; color: rgba(224,224,224,0.5);");
    m_layout->addWidget(m_pathLabel);

    connect(m_state, &AppState::stateChanged, this, &ProgressStrip::onStateChanged);

    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &ProgressStrip::onTick);

    updateDisplay();
}

void ProgressStrip::onStateChanged() {
    updateDisplay();
}

void ProgressStrip::onTick() {
    if (m_state->scanState() == ScanState::Scanning)
        updateDisplay();
}

void ProgressStrip::updateDisplay() {
    auto& s = Strings::instance();
    ScanState ss = m_state->scanState();

    if (ss == ScanState::Idle) {
        hide();
        m_timer.stop();
        return;
    }

    show();

    if (ss == ScanState::Error) {
        m_timer.stop();
        m_progressBar->hide();
        m_statsLabel->hide();
        m_pathLabel->hide();
        setStyleSheet("background-color: rgba(229,57,53,0.2);");
        m_statusLabel->setText(s.t("errors.scan_failed", {{"message", m_state->scanError()}}));
        m_statusLabel->setStyleSheet("font-size: 12px; color: #E53935;");
        m_statusLabel->show();
        return;
    }

    if (ss == ScanState::Building) {
        m_timer.stop();
        setStyleSheet("");
        m_progressBar->setRange(0, 0);
        m_progressBar->show();
        m_statusLabel->setText(s.t("progress.building_chart"));
        m_statusLabel->setStyleSheet("font-size: 12px;");
        m_statusLabel->show();
        m_statsLabel->hide();
        m_pathLabel->hide();
        return;
    }

    if (ss == ScanState::Completed) {
        m_timer.stop();
        m_progressBar->hide();
        m_statsLabel->hide();
        m_pathLabel->hide();
        m_statusLabel->hide();
        setStyleSheet("background-color: rgba(76,175,80,0.1);");
        return;
    }

    // Scanning
    if (!m_timer.isActive()) m_timer.start();
    setStyleSheet("");
    m_statusLabel->setStyleSheet("font-size: 12px;");

    auto progress = m_state->progress();

    if (progress.percent >= 0) {
        m_progressBar->setRange(0, 100);
        m_progressBar->setValue(static_cast<int>(progress.percent * 100));
    } else {
        m_progressBar->setRange(0, 0);
    }
    m_progressBar->show();

    // Stats
    qint64 elapsed = 0;
    if (m_state->scanStartTime() > 0) {
        elapsed = (QDateTime::currentMSecsSinceEpoch() - m_state->scanStartTime()) / 1000;
    }
    int minutes = static_cast<int>(elapsed / 60);
    int seconds = static_cast<int>(elapsed % 60);
    QString elapsedStr = minutes > 0
        ? QString("%1m %2s").arg(minutes).arg(seconds)
        : QString("%1s").arg(seconds);

    QStringList parts;
    parts << s.t("progress.scanning_items") + "...";
    if (progress.estimatedTotalBytes > 0) {
        parts << s.t("progress.accounted", {
            {"accounted", formatSize(progress.bytesAccounted)},
            {"total", formatSize(progress.estimatedTotalBytes)}
        });
    }
    parts << s.t("progress.elapsed", {{"time", elapsedStr}});

    m_statusLabel->setText(parts.join("    "));
    m_statusLabel->show();
    m_statsLabel->hide();

    m_pathLabel->hide();
}
