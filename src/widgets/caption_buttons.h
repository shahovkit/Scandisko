#pragma once

#include <QAbstractButton>
#include <QWidget>
#include <cstdint>

// Minimize, maximize and close, drawn as Windows 11 draws them (Windows 10
// glyphs there), for a toolbar that takes the title bar's place. Maximize is
// greyed out when the window has no maximize button, as in a native title bar.
class CaptionButtons : public QWidget {
    Q_OBJECT
public:
    explicit CaptionButtons(QWidget* parent = nullptr);

protected:
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;   // window state

private:
    QAbstractButton* m_maximize;
    QWidget* m_watched = nullptr;
};

class CaptionButton : public QAbstractButton {
    Q_OBJECT
public:
    enum Kind : std::uint8_t { Minimize, Maximize, Close };
    explicit CaptionButton(Kind kind, QWidget* parent = nullptr);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent*) override;
    bool event(QEvent* event) override;

private:
    Kind m_kind;
};
