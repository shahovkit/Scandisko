#include "toolbar_widget.h"
#include "state/app_state.h"
#include "i18n/strings.h"
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QFileDialog>
#include <QStyle>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <cmath>

// --- Icon factory ---

QIcon ToolbarWidget::makeIcon(int size, std::function<void(QPainter&, QRectF)> paintFn) {
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    paintFn(p, QRectF(0, 0, size, size));
    return QIcon(pm);
}

QIcon ToolbarWidget::sunburstIcon() {
    return makeIcon(32, [](QPainter& p, QRectF r) {
        QPointF c = r.center();
        double rad = r.width() * 0.38;
        // Outer ring
        p.setPen(QPen(QColor(200, 200, 200), 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(c, rad, rad);
        // Inner filled circle
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(200, 200, 200));
        p.drawEllipse(c, rad * 0.45, rad * 0.45);
        // Ring dividers (3 lines from center outward)
        p.setPen(QPen(QColor(200, 200, 200), 1.2));
        for (int i = 0; i < 3; ++i) {
            double angle = i * 2.0 * M_PI / 3.0 - M_PI / 2.0;
            p.drawLine(QPointF(c.x() + rad * 0.45 * std::cos(angle),
                               c.y() + rad * 0.45 * std::sin(angle)),
                       QPointF(c.x() + rad * std::cos(angle),
                               c.y() + rad * std::sin(angle)));
        }
    });
}

QIcon ToolbarWidget::treemapIcon() {
    return makeIcon(32, [](QPainter& p, QRectF r) {
        p.setPen(QPen(QColor(200, 200, 200), 1.2));
        p.setBrush(Qt::NoBrush);
        QRectF box = r.adjusted(5, 6, -5, -6);
        p.drawRect(box);
        // Vertical split at 55%
        double vx = box.left() + box.width() * 0.55;
        p.drawLine(QPointF(vx, box.top()), QPointF(vx, box.bottom()));
        // Horizontal split in right half at 45%
        double hy = box.top() + box.height() * 0.45;
        p.drawLine(QPointF(vx, hy), QPointF(box.right(), hy));
    });
}

QIcon ToolbarWidget::flamegraphIcon() {
    return makeIcon(32, [](QPainter& p, QRectF r) {
        p.setPen(Qt::NoPen);
        QColor c(200, 200, 200);
        double x = r.left() + 5, w = r.width() - 10;
        double rowH = (r.height() - 12) / 4.0;
        double y = r.bottom() - 6;
        // Stacked bars, narrowing upward
        double widths[] = {1.0, 0.75, 0.5, 0.3};
        for (int i = 0; i < 4; ++i) {
            y -= rowH;
            double bw = w * widths[i];
            double bx = x + (w - bw) / 2.0;
            p.setBrush(c.lighter(100 + i * 20));
            p.drawRect(QRectF(bx, y, bw, rowH - 1));
        }
    });
}

QIcon ToolbarWidget::settingsIcon() {
    return makeIcon(32, [](QPainter& p, QRectF r) {
        QPointF c = r.center();
        double outerR = r.width() * 0.38;
        double innerR = outerR * 0.62;
        int teeth = 8;
        // Draw gear
        QPainterPath gear;
        for (int i = 0; i < teeth * 2; ++i) {
            double angle = i * M_PI / teeth - M_PI / 2.0;
            double rad = (i % 2 == 0) ? outerR : innerR;
            QPointF pt(c.x() + rad * std::cos(angle), c.y() + rad * std::sin(angle));
            if (i == 0) gear.moveTo(pt);
            else gear.lineTo(pt);
        }
        gear.closeSubpath();
        p.setPen(QPen(QColor(200, 200, 200), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawPath(gear);
        // Center hole
        p.drawEllipse(c, outerR * 0.28, outerR * 0.28);
    });
}

QIcon ToolbarWidget::sunIcon() {
    return makeIcon(32, [](QPainter& p, QRectF r) {
        QPointF c = r.center();
        double coreR = r.width() * 0.18;
        double rayR = r.width() * 0.36;
        QColor col(200, 200, 200);
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        p.drawEllipse(c, coreR, coreR);
        // Rays
        p.setPen(QPen(col, 1.5));
        for (int i = 0; i < 8; ++i) {
            double angle = i * M_PI / 4.0;
            p.drawLine(QPointF(c.x() + (coreR + 2) * std::cos(angle),
                               c.y() + (coreR + 2) * std::sin(angle)),
                       QPointF(c.x() + rayR * std::cos(angle),
                               c.y() + rayR * std::sin(angle)));
        }
    });
}

QIcon ToolbarWidget::moonIcon() {
    return makeIcon(32, [](QPainter& p, QRectF r) {
        QPointF c = r.center();
        double rad = r.width() * 0.32;
        QColor col(200, 200, 200);
        // Moon crescent: full circle minus offset circle
        QPainterPath moon;
        moon.addEllipse(c, rad, rad);
        QPainterPath cutout;
        cutout.addEllipse(QPointF(c.x() + rad * 0.45, c.y() - rad * 0.15), rad * 0.8, rad * 0.8);
        moon = moon.subtracted(cutout);
        p.setPen(Qt::NoPen);
        p.setBrush(col);
        p.drawPath(moon);
    });
}

// --- Widget ---

ToolbarWidget::ToolbarWidget(AppState* state, QWidget* parent)
    : QWidget(parent), m_state(state)
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 4, 8, 4);
    layout->setSpacing(8);

    m_choosePathBtn = new QPushButton;
    layout->addWidget(m_choosePathBtn);

    m_pathLabel = new QLabel;
    m_pathLabel->setStyleSheet("color: rgba(224,224,224,0.7); font-size: 13px;");
    m_pathLabel->setMaximumWidth(300);
    layout->addWidget(m_pathLabel);

    m_scanBtn = new QPushButton;
    m_scanBtn->setProperty("primary", true);
    layout->addWidget(m_scanBtn);

    m_refreshBtn = new QPushButton;
    layout->addWidget(m_refreshBtn);

    m_loadBtn = new QPushButton;
    m_loadBtn->hide();
    layout->addWidget(m_loadBtn);

    m_saveBtn = new QPushButton;
    m_saveBtn->hide();
    layout->addWidget(m_saveBtn);

    layout->addStretch();

    m_settingsBtn = new QPushButton;
    m_settingsBtn->setIcon(settingsIcon());
    m_settingsBtn->setFixedSize(32, 28);
    layout->addWidget(m_settingsBtn);

    m_themeBtn = new QPushButton;
    m_themeBtn->setFixedSize(32, 28);
    layout->addWidget(m_themeBtn);

    // Connections
    connect(m_choosePathBtn, &QPushButton::clicked, this, &ToolbarWidget::choosePath);

    connect(m_scanBtn, &QPushButton::clicked, this, [this]() {
        auto ss = m_state->scanState();
        if (ss == ScanState::Scanning) {
            m_state->cancelScan();
        } else if (!m_state->targetPath().isEmpty()) {
            m_state->startScan(m_state->targetPath());
        } else {
            choosePath();
        }
    });

    connect(m_refreshBtn, &QPushButton::clicked, this, [this]() {
        if (!m_state->targetPath().isEmpty())
            m_state->startScan(m_state->targetPath());
    });

    connect(m_loadBtn, &QPushButton::clicked, this, [this]() { m_state->loadScanData(); });
    connect(m_saveBtn, &QPushButton::clicked, this, [this]() { m_state->saveScanData(); });

    connect(m_settingsBtn, &QPushButton::clicked, this, [this]() { m_state->toggleSettings(); });
    connect(m_themeBtn, &QPushButton::clicked, this, [this]() { m_state->toggleTheme(); });

    connect(m_state, &AppState::stateChanged, this, &ToolbarWidget::onStateChanged);
    connect(m_state, &AppState::languageChanged, this, &ToolbarWidget::onLanguageChanged);

    updateTexts();
    updateUI();
}

void ToolbarWidget::choosePath() {
    QString dir = QFileDialog::getExistingDirectory(this,
        Strings::instance().t("toolbar.choose_path"), m_state->targetPath());
    if (!dir.isEmpty()) {
        m_state->startScan(dir);
    }
}

void ToolbarWidget::onStateChanged() {
    updateUI();
}

void ToolbarWidget::onLanguageChanged() {
    updateTexts();
}

void ToolbarWidget::updateTexts() {
    auto& s = Strings::instance();
    m_choosePathBtn->setText(s.t("toolbar.choose_path"));
    m_refreshBtn->setText(s.t("toolbar.refresh"));
    m_settingsBtn->setToolTip(s.t("toolbar.settings"));
}

void ToolbarWidget::updateUI() {
    auto& s = Strings::instance();
    bool isScanning = m_state->scanState() == ScanState::Scanning;
    bool isCompleted = m_state->scanState() == ScanState::Completed;

    m_choosePathBtn->setEnabled(!isScanning);

    if (!m_state->targetPath().isEmpty()) {
        m_pathLabel->setText(m_state->targetPath());
        m_pathLabel->show();
    } else {
        m_pathLabel->hide();
    }

    if (isScanning) {
        m_scanBtn->setText(s.t("toolbar.cancel"));
        m_scanBtn->setProperty("primary", false);
        m_scanBtn->setProperty("danger", true);
    } else {
        m_scanBtn->setText(s.t("toolbar.scan"));
        m_scanBtn->setProperty("primary", true);
        m_scanBtn->setProperty("danger", false);
    }
    m_scanBtn->style()->unpolish(m_scanBtn);
    m_scanBtn->style()->polish(m_scanBtn);

    m_refreshBtn->setEnabled(!isScanning && !m_state->targetPath().isEmpty());

    // Dev mode buttons
    bool devMode = m_state->devMode();
    m_loadBtn->setVisible(devMode);
    m_loadBtn->setText("Load Scan");
    m_loadBtn->setEnabled(!isScanning);

    m_saveBtn->setVisible(devMode && m_state->tree() != nullptr);
    m_saveBtn->setText("Save");

    // Theme button icon
    m_themeBtn->setIcon(m_state->themeMode() == AppThemeMode::Dark ? sunIcon() : moonIcon());
    m_themeBtn->setToolTip(m_state->themeMode() == AppThemeMode::Dark
                           ? s.t("toolbar.switch_to_light")
                           : s.t("toolbar.switch_to_dark"));
}
