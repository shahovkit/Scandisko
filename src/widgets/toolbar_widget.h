#pragma once

#include <QWidget>
#include <QIcon>

class AppState;
class QPushButton;
class QLabel;

class ToolbarWidget : public QWidget {
    Q_OBJECT

public:
    explicit ToolbarWidget(AppState* state, QWidget* parent = nullptr);

signals:
    void settingsRequested();

private slots:
    void onStateChanged();
    void onLanguageChanged();

private:
    void choosePath();
    void updateTexts();
    void updateUI();

    static QIcon makeIcon(int size, std::function<void(QPainter&, QRectF)> paintFn);
    static QIcon sunburstIcon();
    static QIcon treemapIcon();
    static QIcon flamegraphIcon();
    static QIcon settingsIcon();

    AppState* m_state;

    QPushButton* m_choosePathBtn;
    QLabel* m_pathLabel;
    QPushButton* m_scanBtn;
    QPushButton* m_refreshBtn;

    QPushButton* m_settingsBtn;
};
