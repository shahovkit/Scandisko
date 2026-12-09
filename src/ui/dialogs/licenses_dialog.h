#pragma once

#include <QDialog>

class QButtonGroup;
class QPlainTextEdit;

// The terms the app ships under, as built into it (resources.qrc), so even the
// single-file Windows exe carries them: NOTICE.md (copyright, the reserved name
// and logo, Qt's notice), the GPL v3 and Qt's LGPL v3. Opened from Settings.
class LicensesDialog : public QDialog {
    Q_OBJECT

public:
    explicit LicensesDialog(QWidget* parent = nullptr);

private:
    void showDocument(int index);

    QButtonGroup* m_tabs;
    QPlainTextEdit* m_text;
};
