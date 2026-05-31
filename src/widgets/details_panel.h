#pragma once

#include <QWidget>
#include <QPropertyAnimation>

class AppState;
class QLabel;
class QPushButton;
class QVBoxLayout;
class QScrollArea;

class DetailsPanel : public QWidget {
    Q_OBJECT
    Q_PROPERTY(int panelWidth READ panelWidth WRITE setPanelWidth)

public:
    explicit DetailsPanel(AppState* state, QWidget* parent = nullptr);

    int panelWidth() const { return maximumWidth(); }
    void setPanelWidth(int w);
    void animateShow();
    void animateHide();

private slots:
    void onStateChanged();

private:
    void updateDisplay();

    AppState* m_state;
    QScrollArea* m_scrollArea;
    QWidget* m_content;
    QVBoxLayout* m_contentLayout;
    QPropertyAnimation* m_animation;
    bool m_visible = false;
    static const int PanelWidth = 280;
};
