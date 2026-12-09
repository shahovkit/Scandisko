#pragma once

#include <QMainWindow>

class AppState;
class QAction;
class QMenu;
class QStackedWidget;
class DrivesPage;
class ScanPage;
class ResultsPage;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(AppState* state, QWidget* parent = nullptr);

protected:
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;   // toolbar drags, window menu

private:
    int minimumClientWidth() const;

    void openSettings();
    void fixAccess();
    void restartAsAdmin();
    void showPageForState();
    void onStateChanged();
    void onLanguageChanged();
#ifdef Q_OS_MACOS
    void buildSettingsMenu();
    void updateMenuTexts();
#endif

    AppState* m_state;
    QStackedWidget* m_pages;
    DrivesPage* m_drivesPage;
    ScanPage* m_scanPage;
    ResultsPage* m_resultsPage;
#ifdef Q_OS_MACOS
    QMenu* m_settingsMenu = nullptr;
    QAction* m_settingsAction = nullptr;
#endif
};
