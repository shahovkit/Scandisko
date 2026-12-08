#pragma once

#include "ui/style/icons.h"
#include <QAbstractButton>
#include <QWidget>

class QLabel;
class MenuRow;

// Right-click menu for a chart item: name and sizes on top, then
// Show in Explorer (Finder on macOS) / Copy path / Delete…
class ItemMenu : public QWidget {
    Q_OBJECT

public:
    explicit ItemMenu(QWidget* parent = nullptr);

    void popup(const QString& name, const QString& sizeLine, const QPoint& globalPos);
    void setDeleteVisible(bool visible);

signals:
    void showInExplorer();
    void copyPath();
    void trashRequested();
    void deletePermanentlyRequested();
    void closed();

protected:
    void paintEvent(QPaintEvent*) override;
    void hideEvent(QHideEvent*) override;

private:
    QLabel* m_name;
    QLabel* m_sizes;
    MenuRow* m_show;
    MenuRow* m_copy;
    MenuRow* m_trash;
    MenuRow* m_delete;
    QWidget* m_deleteDivider;
};

// One row of ItemMenu.
class MenuRow : public QAbstractButton {
    Q_OBJECT
public:
    MenuRow(Icon icon, bool danger, QWidget* parent = nullptr);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    Icon m_icon;
    bool m_danger;
    bool m_hover = false;
};
