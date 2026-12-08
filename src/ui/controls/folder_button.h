#pragma once

#include <QAbstractButton>
#include <QSize>

// "Scan a specific folder…" with a dashed outline.
class FolderButton : public QAbstractButton {
    Q_OBJECT
public:
    explicit FolderButton(QWidget* parent = nullptr);
    QSize sizeHint() const override { return {300, 58}; }

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    bool m_hover = false;
};
