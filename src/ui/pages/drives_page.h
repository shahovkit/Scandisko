#pragma once

#include "platform/system_info.h"
#include <QList>
#include <QSet>
#include <QString>
#include <QWidget>

class AppState;
class DriveCard;
class FolderButton;
class QGridLayout;
class QLabel;
class QPushButton;
class QFrame;

// Start page: pick a drive (or a folder) to scan.
class DrivesPage : public QWidget {
    Q_OBJECT

public:
    explicit DrivesPage(AppState* state, QWidget* parent = nullptr);

    // The bar along the top; the main window fits it to the title bar.
    QFrame* toolbar() const { return m_toolbar; }

    // Re-enumerate volumes and refresh all texts.
    void refresh();

    // Show or hide the note about reaching protected folders (administrator
    // rights on Windows, Full Disk Access on macOS).
    void updateAccessNote();

    // Unpick all drives (used when starting a new scan from the results page).
    void clearSelection();

signals:
    void settingsRequested();
    void accessFixRequested();   // the note's button: see SystemInfo::accessFix()

private:
    QFrame* buildToolbar();
    // The page's middle, which scrolls: title, drive cards, folder button and notes.
    QWidget* buildContent();
    // Protected-folders note: administrator rights (Windows), Full Disk Access (macOS).
    QFrame* buildAccessNote();
    // The bar along the foot: what is picked, and the scan button.
    QFrame* buildActionBar();
    void toggle(const QString& rootPath);
    void updateSelection();
    QList<const SystemInfo::Volume*> selectedVolumes() const;
    void startSelected();
    void chooseFolder();
    void updateActionBar();

    AppState* m_state = nullptr;
    QFrame* m_toolbar = nullptr;
    QLabel* m_eyebrow = nullptr;
    QLabel* m_title = nullptr;
    QWidget* m_gridHost = nullptr;
    QGridLayout* m_grid = nullptr;
    QList<DriveCard*> m_cards;
    FolderButton* m_folderBtn = nullptr;
    QFrame* m_accessNote = nullptr;
    QLabel* m_accessText = nullptr;
    QPushButton* m_accessBtn = nullptr;
    QLabel* m_error = nullptr;
    QLabel* m_readyLabel = nullptr;
    QLabel* m_selectedLabel = nullptr;
    QPushButton* m_scanBtn = nullptr;
    QSet<QString> m_selected;   // root paths of the picked drives
    bool m_defaultPicked = false; // the default drive is picked only once
};
