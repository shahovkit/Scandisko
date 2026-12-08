#pragma once

#include "core/scan_tree.h"
#include "platform/system_info.h"
#include <QColor>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class AppState;
class LegendWidget;
class SunburstWidget;
class IconButton;
class ItemMenu;
class QFrame;
class QLabel;
class QPushButton;

// Clickable path of the current folder; drops leading parts when narrow.
class BreadcrumbBar : public QWidget {
    Q_OBJECT
public:
    explicit BreadcrumbBar(QWidget* parent = nullptr);
    void setCrumbs(const QStringList& names, const QVector<NodeIndex>& nodes);
    QSize sizeHint() const override { return {200, 28}; }
    QSize minimumSizeHint() const override { return {40, 28}; }

signals:
    void crumbClicked(NodeIndex node);

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    struct Item {
        QString text;
        NodeIndex node;
        QRectF rect;
        bool isLast;
        bool chevronBefore;
    };
    QVector<Item> layoutItems() const;

    QStringList m_names;
    QVector<NodeIndex> m_nodes;
    int m_hover = -1;
};

// Status bar line: color chip, bright name, muted details; elided to fit.
class StatusLine : public QWidget {
    Q_OBJECT
public:
    explicit StatusLine(QWidget* parent = nullptr);
    void set(const QColor& chip, const QString& name, const QString& info);
    QSize minimumSizeHint() const override { return {40, 20}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QColor m_chip;
    QString m_name, m_info;
};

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
    QFrame* m_toolbar;
    void updateTexts();
    void updateStatus();
    void showItemMenu(int segmentIndex, const QPoint& globalPos);
    void confirmAndDelete(NodeIndex idx);

    AppState* m_state;
    IconButton* m_backBtn;
    IconButton* m_homeBtn;
    BreadcrumbBar* m_crumbs;
    QPushButton* m_sizeBtn;
    QPushButton* m_diskBtn;
    IconButton* m_rescanBtn;
    IconButton* m_settingsBtn;
    QPushButton* m_newScanBtn;
    SunburstWidget* m_chart;
    LegendWidget* m_legend;
    StatusLine* m_status;
    QWidget* m_skipped;
    QLabel* m_skippedText;
    QPushButton* m_accessBtn;
    SystemInfo::AccessFix m_accessFix = SystemInfo::AccessFix::None;
    ItemMenu* m_menu;
    NodeIndex m_menuNode = NoNode;
};
