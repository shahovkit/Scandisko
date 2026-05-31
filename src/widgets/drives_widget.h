#pragma once

#include <QWidget>

class QVBoxLayout;
class QLabel;

// Idle-state landing view: lists mounted volumes as clickable cards so the user
// can start a scan with a single click. Drives are enumerated via QStorageInfo,
// so no platform backend involvement is required.
class DrivesWidget : public QWidget {
    Q_OBJECT

public:
    explicit DrivesWidget(QWidget* parent = nullptr);

    // Re-enumerate mounted volumes and rebuild the cards. Also picks up the
    // current language, so call this when the view becomes visible or the
    // language changes.
    void refresh();

signals:
    void driveSelected(const QString& rootPath);

private:
    QLabel* m_header;
    QWidget* m_tilesContainer;
    QVBoxLayout* m_tilesLayout;
};
