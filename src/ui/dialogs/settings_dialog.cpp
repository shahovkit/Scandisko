#include "ui/dialogs/settings_dialog.h"
#include "i18n/strings.h"
#include "state/app_state.h"
#include "ui/dialogs/licenses_dialog.h"
#include "ui/style/theme.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

SettingsDialog::SettingsDialog(AppState* state, QWidget* parent) : QDialog(parent), m_state(state) {
    setModal(true);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 16, 20, 16);
    layout->setSpacing(8);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    // Language
    m_langLabel = new QLabel;
    m_langLabel->setStyleSheet(QStringLiteral("font-weight: 500;"));
    layout->addWidget(m_langLabel);

    m_langEn = new QRadioButton(QStringLiteral("English"));
    connect(m_langEn, &QRadioButton::clicked, this, [this] { m_state->setLanguage(QStringLiteral("en")); });
    layout->addWidget(m_langEn);

    m_langRu = new QRadioButton(QString::fromUtf8("Русский"));
    connect(m_langRu, &QRadioButton::clicked, this, [this] { m_state->setLanguage(QStringLiteral("ru")); });
    layout->addWidget(m_langRu);

    auto* langGroup = new QButtonGroup(this);
    langGroup->addButton(m_langEn);
    langGroup->addButton(m_langRu);

    layout->addSpacing(8);

    // Chart
    m_chartLabel = new QLabel;
    m_chartLabel->setStyleSheet(QStringLiteral("font-weight: 500;"));
    layout->addWidget(m_chartLabel);

    m_chartLabels = new QCheckBox;
    connect(m_chartLabels, &QCheckBox::toggled, m_state, &AppState::setChartLabels);
    layout->addWidget(m_chartLabels);

#ifdef SCANDISKO_DEV_TOOLS
    layout->addSpacing(8);

    // Scan
    m_scanLabel = new QLabel;
    m_scanLabel->setStyleSheet(QStringLiteral("font-weight: 500;"));
    layout->addWidget(m_scanLabel);

    m_endlessScan = new QCheckBox;
    connect(m_endlessScan, &QCheckBox::toggled, m_state, &AppState::setEndlessScan);
    layout->addWidget(m_endlessScan);
#endif

    layout->addSpacing(8);

    addAboutSection(layout);

    layout->addSpacing(8);

    auto* buttonRow = new QHBoxLayout;
    buttonRow->addStretch();
    m_closeBtn = new QPushButton;
    m_closeBtn->setDefault(true);
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::accept);
    buttonRow->addWidget(m_closeBtn);
    layout->addLayout(buttonRow);

    connect(m_state, &AppState::stateChanged, this, &SettingsDialog::onStateChanged);
    connect(m_state, &AppState::languageChanged, this, &SettingsDialog::onLanguageChanged);

    updateTexts();
    updateSelection();
}

// About: version, copyright, and the licenses built into the app.
void SettingsDialog::addAboutSection(QVBoxLayout* layout) {
    m_aboutLabel = new QLabel;
    m_aboutLabel->setStyleSheet(QStringLiteral("font-weight: 500;"));
    layout->addWidget(m_aboutLabel);

    m_versionLabel = new QLabel;
    layout->addWidget(m_versionLabel);

    m_copyrightLabel = new QLabel;
    m_copyrightLabel->setStyleSheet(Theme::textStyle(Theme::TextDim));
    layout->addWidget(m_copyrightLabel);

    auto* licensesRow = new QHBoxLayout;
    m_licensesBtn = new QPushButton;
    connect(m_licensesBtn, &QPushButton::clicked, this, [this] {
        LicensesDialog dialog(this);
        dialog.exec();
    });
    licensesRow->addWidget(m_licensesBtn);
    licensesRow->addStretch();
    layout->addLayout(licensesRow);
}

void SettingsDialog::onStateChanged() {
    updateSelection();
}

void SettingsDialog::onLanguageChanged() {
    updateTexts();
}

void SettingsDialog::updateTexts() {
    auto& s = Strings::instance();
    setWindowTitle(s.t("settings.title"));
    m_langLabel->setText(s.t("settings.language"));
    m_chartLabel->setText(s.t("settings.chart"));
    m_chartLabels->setText(s.t("settings.chart_labels"));
#ifdef SCANDISKO_DEV_TOOLS
    m_scanLabel->setText(s.t("settings.scan"));
    m_endlessScan->setText(s.t("settings.endless_scan"));
#endif
    m_aboutLabel->setText(s.t("settings.about"));
    m_versionLabel->setText(s.t("settings.version", {{"version", QCoreApplication::applicationVersion()}}));
    m_copyrightLabel->setText(s.t("settings.copyright"));
    m_licensesBtn->setText(s.t("settings.licenses"));
    m_closeBtn->setText(s.t("actions.close"));
}

void SettingsDialog::updateSelection() {
    m_langEn->setChecked(m_state->language() == u"en");
    m_langRu->setChecked(m_state->language() == u"ru");
    m_chartLabels->setChecked(m_state->chartLabels());
#ifdef SCANDISKO_DEV_TOOLS
    m_endlessScan->setChecked(m_state->endlessScan());
#endif
}
