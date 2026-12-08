#pragma once

#include "ui/style/icons.h"
#include <QAbstractButton>
#include <QSize>

// Flat square icon button: muted icon, lit with a rounded fill on hover.
class IconButton : public QAbstractButton {
    Q_OBJECT
public:
    explicit IconButton(Icon icon, int side = 30, int iconSize = 15, QWidget* parent = nullptr);
    QSize sizeHint() const override { return {m_side, m_side}; }

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    Icon m_icon;
    int m_side;
    int m_iconSize;
    bool m_hover = false;
};
