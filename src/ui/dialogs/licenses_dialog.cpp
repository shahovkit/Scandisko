#include "ui/dialogs/licenses_dialog.h"
#include "i18n/strings.h"
#include <QButtonGroup>
#include <QFile>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>
#include <array>
#include <cstddef>

namespace {

struct Document {
    const char* titleKey;
    const char* path;   // in resources.qrc
};

constexpr std::array<Document, 3> Documents{{
    {"licenses.notice", ":/licenses/NOTICE.md"},
    {"licenses.gpl", ":/licenses/LICENSE"},
    {"licenses.lgpl", ":/licenses/LGPL-3.0-only.txt"},
}};

QString readResource(const char* path) {
    QFile file(QString::fromLatin1(path));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    return QString::fromUtf8(file.readAll());
}

} // namespace

LicensesDialog::LicensesDialog(QWidget* parent) : QDialog(parent) {
    auto& s = Strings::instance();
    setModal(true);
    setWindowTitle(s.t("licenses.title"));
    resize(660, 540);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(10);

    // One button per document; the shown one is highlighted (kind="primary").
    auto* tabRow = new QHBoxLayout;
    tabRow->setSpacing(6);
    m_tabs = new QButtonGroup(this);
    for (int i = 0; i < int(Documents.size()); ++i) {
        auto* button = new QPushButton(s.t(Documents[i].titleKey));
        m_tabs->addButton(button, i);
        tabRow->addWidget(button);
    }
    tabRow->addStretch();
    layout->addLayout(tabRow);
    connect(m_tabs, &QButtonGroup::idClicked, this, &LicensesDialog::showDocument);

    m_text = new QPlainTextEdit;
    m_text->setReadOnly(true);
    m_text->setFrameShape(QFrame::NoFrame);
    m_text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    layout->addWidget(m_text, 1);

    auto* buttonRow = new QHBoxLayout;
    auto* aboutQt = new QPushButton(s.t("licenses.about_qt"));
    connect(aboutQt, &QPushButton::clicked, this, [this] { QMessageBox::aboutQt(this); });
    buttonRow->addWidget(aboutQt);
    buttonRow->addStretch();
    auto* closeBtn = new QPushButton(s.t("actions.close"));
    closeBtn->setDefault(true);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    buttonRow->addWidget(closeBtn);
    layout->addLayout(buttonRow);

    showDocument(0);
}

void LicensesDialog::showDocument(int index) {
    const QList<QAbstractButton*> buttons = m_tabs->buttons();
    for (QAbstractButton* button : buttons) {
        const bool shown = m_tabs->id(button) == index;
        button->setProperty("kind", shown ? QStringLiteral("primary") : QString());
        button->style()->unpolish(button);
        button->style()->polish(button);
    }
    m_text->setPlainText(readResource(Documents[std::size_t(index)].path));
}
