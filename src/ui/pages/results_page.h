#pragma once

#include "core/scan_tree.h"
#include "platform/system_info.h"
#include <QWidget>

class AppState;
class BreadcrumbBar;
class LegendWidget;
class StatusLine;
class SunburstWidget;
class IconButton;
class ItemMenu;
class QFrame;
class QLabel;
class QPushButton;

// The scan results: the sunburst of the current folder with its legend, a
// toolbar to move about and switch the size mode, and a status bar.
class ResultsPage : public QWidget {
    Q_OBJECT

public:
    explicit ResultsPage(AppState* state, QWidget* parent = nullptr);

    // The bar along the top; the main window fits it to the title bar.
    QFrame* toolbar() const { return m_toolbar; }

    void updateFromState();
    void setDiscoTime(double seconds);

    // Re-check whether protected folders can be reached (e.g. after Full Disk
    // Access was turned on) and update the skipped-folders button.
    void updateAccess();

signals:
    void settingsRequested();
    void accessFixRequested();   // the status bar's button: see SystemInfo::accessFix()

private:
    QFrame* buildToolbar();
    // The Size / On disk switch.
    QFrame* buildSizeSwitch();
    QFrame* buildStatusBar();
    void connectSignals();
    void updateTexts();
    void updateCrumbs();
    void updateStatus();
    void showItemMenu(int segmentIndex, const QPoint& globalPos);
    void confirmAndDelete(NodeIndex idx);

    AppState* m_state = nullptr;
    QFrame* m_toolbar = nullptr;
    IconButton* m_backBtn = nullptr;
    IconButton* m_homeBtn = nullptr;
    BreadcrumbBar* m_crumbs = nullptr;
    QPushButton* m_sizeBtn = nullptr;
    QPushButton* m_diskBtn = nullptr;
    IconButton* m_rescanBtn = nullptr;
    IconButton* m_settingsBtn = nullptr;
    QPushButton* m_newScanBtn = nullptr;
    SunburstWidget* m_chart = nullptr;
    LegendWidget* m_legend = nullptr;
    StatusLine* m_status = nullptr;
    QWidget* m_skipped = nullptr;
    QLabel* m_skippedText = nullptr;
    QPushButton* m_accessBtn = nullptr;
    SystemInfo::AccessFix m_accessFix = SystemInfo::AccessFix::None;
    ItemMenu* m_menu = nullptr;
    NodeIndex m_menuNode = NoNode;
};
