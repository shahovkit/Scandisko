#include "drives_widget.h"
#include "charts/chart_colors.h"
#include "i18n/strings.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QLabel>
#include <QPushButton>
#include <QProgressBar>
#include <QStorageInfo>
#include <QSet>
#include <QByteArray>

#include <algorithm>

namespace {

// Pseudo / virtual filesystems that don't represent a real storage device the
// user would want to scan. QStorageInfo lists these alongside real volumes.
bool isVirtualVolume(const QStorageInfo& vol) {
    static const QSet<QByteArray> kVirtualTypes = {
        "devfs", "devtmpfs", "tmpfs", "ramfs", "autofs", "auto",
        "proc", "sysfs", "cgroup", "cgroup2", "overlay", "squashfs",
        "mqueue", "debugfs", "tracefs", "fusectl", "configfs", "securityfs",
        "pstore", "bpf", "nsfs", "binfmt_misc", "fdescfs", "procfs", "kernfs",
        "map", "nullfs"
    };
    return kVirtualTypes.contains(vol.fileSystemType().toLower());
}

} // namespace

DrivesWidget::DrivesWidget(QWidget* parent) : QWidget(parent) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outer->addWidget(scroll);

    auto* content = new QWidget;
    auto* contentLayout = new QHBoxLayout(content);
    contentLayout->setContentsMargins(24, 24, 24, 24);
    contentLayout->addStretch();

    m_tilesContainer = new QWidget;
    m_tilesContainer->setMaximumWidth(440);
    m_tilesLayout = new QVBoxLayout(m_tilesContainer);
    m_tilesLayout->setContentsMargins(0, 0, 0, 0);
    m_tilesLayout->setSpacing(10);

    m_header = new QLabel;
    m_header->setStyleSheet("font-size: 15px; font-weight: 600; color: rgba(224,224,224,0.85);");
    m_tilesLayout->addWidget(m_header);
    m_tilesLayout->addSpacing(4);
    m_tilesLayout->addStretch();

    contentLayout->addWidget(m_tilesContainer, 1);
    contentLayout->addStretch();
    scroll->setWidget(content);
}

void DrivesWidget::refresh() {
    auto& s = Strings::instance();
    m_header->setText(s.t("drives.select"));

    // Drop existing cards, keeping the header (index 0), its spacer (index 1)
    // and the trailing stretch.
    while (m_tilesLayout->count() > 3) {
        QLayoutItem* item = m_tilesLayout->takeAt(2);
        if (QWidget* w = item->widget()) w->deleteLater();
        delete item;
    }

    QList<QStorageInfo> volumes = QStorageInfo::mountedVolumes();
    std::sort(volumes.begin(), volumes.end(), [](const QStorageInfo& a, const QStorageInfo& b) {
        return a.displayName().localeAwareCompare(b.displayName()) < 0;
    });

    int insertAt = 2; // after header + spacer, before the trailing stretch
    for (const QStorageInfo& vol : volumes) {
        if (!vol.isValid() || !vol.isReady() || vol.bytesTotal() <= 0)
            continue;
        if (isVirtualVolume(vol))
            continue;

        const QString root = vol.rootPath();
        const qint64 total = vol.bytesTotal();
        const qint64 free = vol.bytesAvailable();
        const qint64 used = std::max<qint64>(total - free, 0);
        const int usedPct = static_cast<int>((used * 100) / total);

        QString name = vol.displayName();
        if (name.isEmpty()) name = root;

        auto* tile = new QPushButton;
        tile->setCursor(Qt::PointingHandCursor);
        tile->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        tile->setMinimumHeight(72);
        tile->setStyleSheet(
            "QPushButton { text-align: left; padding: 12px 14px; border-radius: 8px;"
            " border: 1px solid rgba(255,255,255,0.12); background: rgba(255,255,255,0.04); }"
            "QPushButton:hover { background: rgba(255,255,255,0.10); border-color: rgba(255,255,255,0.25); }");

        auto* tl = new QVBoxLayout(tile);
        tl->setContentsMargins(14, 12, 14, 12);
        tl->setSpacing(8);

        auto* topRow = new QHBoxLayout;
        topRow->setContentsMargins(0, 0, 0, 0);
        auto* nameLbl = new QLabel(name);
        nameLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
        nameLbl->setStyleSheet("font-size: 14px; font-weight: 600;");
        auto* sizeLbl = new QLabel(s.t("drives.free_of", {
            {"free", formatSize(free)},
            {"total", formatSize(total)}
        }));
        sizeLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
        sizeLbl->setStyleSheet("font-size: 12px; color: rgba(224,224,224,0.6);");
        topRow->addWidget(nameLbl);
        topRow->addStretch();
        topRow->addWidget(sizeLbl);
        tl->addLayout(topRow);

        auto* bar = new QProgressBar;
        bar->setRange(0, 100);
        bar->setValue(usedPct);
        bar->setTextVisible(false);
        bar->setFixedHeight(6);
        bar->setAttribute(Qt::WA_TransparentForMouseEvents);
        bar->setStyleSheet(
            "QProgressBar { border: none; border-radius: 3px; background: rgba(255,255,255,0.10); }"
            "QProgressBar::chunk { border-radius: 3px; background: #4C9AFF; }");
        tl->addWidget(bar);

        connect(tile, &QPushButton::clicked, this, [this, root]() {
            emit driveSelected(root);
        });

        m_tilesLayout->insertWidget(insertAt++, tile);
    }
}
