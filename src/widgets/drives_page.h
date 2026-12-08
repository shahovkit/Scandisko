#pragma once

#include "platform/system_info.h"
#include <QAbstractButton>
#include <QSet>
#include <QWidget>

class AppState;
class QGridLayout;
class QLabel;
class QPushButton;
class QFrame;

// One volume: icon, name, usage ring, usage bar, free space.
class DriveCard : public QAbstractButton {
    Q_OBJECT
public:
    explicit DriveCard(const SystemInfo::Volume& volume, QWidget* parent = nullptr);
    const SystemInfo::Volume& volume() const { return m_volume; }
    void setSelected(bool on);
    QSize sizeHint() const override { return {300, 114}; }
    QSize minimumSizeHint() const override { return {220, 114}; }

signals:
    void activated();   // Enter: scan this drive alone

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;
    void keyPressEvent(QKeyEvent*) override;

private:
    SystemInfo::Volume m_volume;
    bool m_selected = false;
    bool m_hover = false;
};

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
    QFrame* m_toolbar;
    void toggle(const QString& rootPath);
    void updateSelection();
    QList<const SystemInfo::Volume*> selectedVolumes() const;
    void startSelected();
    void chooseFolder();
    void updateActionBar();

    AppState* m_state;
    QLabel* m_eyebrow;
    QLabel* m_title;
    QWidget* m_gridHost;
    QGridLayout* m_grid;
    QList<DriveCard*> m_cards;
    FolderButton* m_folderBtn;
    QFrame* m_accessNote;
    QLabel* m_accessText;
    QPushButton* m_accessBtn;
    QLabel* m_error;
    QLabel* m_readyLabel;
    QLabel* m_selectedLabel;
    QPushButton* m_scanBtn;
    QSet<QString> m_selected;   // root paths of the picked drives
    bool m_defaultPicked = false; // the default drive is picked only once
};
