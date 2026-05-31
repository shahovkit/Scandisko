#include "settings_dialog.h"
#include "state/app_state.h"
#include "i18n/strings.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QRadioButton>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QFrame>

SettingsDialog::SettingsDialog(AppState* state, QWidget* parent)
    : QDialog(parent, Qt::FramelessWindowHint | Qt::Dialog), m_state(state)
{
    setModal(true);
    setFixedWidth(360);
    setAttribute(Qt::WA_TranslucentBackground);

    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(0, 0, 0, 0);

    auto* container = new QWidget;
    container->setStyleSheet("background-color: #16213E; border-radius: 12px; padding: 20px;");
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(8);

    // Title row
    auto* titleRow = new QHBoxLayout;
    m_titleLabel = new QLabel;
    m_titleLabel->setStyleSheet("font-size: 18px; font-weight: bold;");
    titleRow->addWidget(m_titleLabel);
    titleRow->addStretch();
    auto* closeBtn = new QPushButton("X");
    closeBtn->setFixedSize(28, 28);
    connect(closeBtn, &QPushButton::clicked, this, [this]() { m_state->toggleSettings(); });
    titleRow->addWidget(closeBtn);
    layout->addLayout(titleRow);

    layout->addSpacing(8);

    // Language
    m_langLabel = new QLabel;
    m_langLabel->setStyleSheet("font-weight: 500;");
    layout->addWidget(m_langLabel);

    m_langEn = new QRadioButton("English");
    connect(m_langEn, &QRadioButton::clicked, this, [this]() { m_state->setLanguage("en"); });
    layout->addWidget(m_langEn);

    m_langRu = new QRadioButton(QString::fromUtf8("Русский"));
    connect(m_langRu, &QRadioButton::clicked, this, [this]() { m_state->setLanguage("ru"); });
    layout->addWidget(m_langRu);

    layout->addSpacing(8);

    // Color mode
    m_colorLabel = new QLabel;
    m_colorLabel->setStyleSheet("font-weight: 500;");
    layout->addWidget(m_colorLabel);

    m_colorCategory = new QRadioButton;
    connect(m_colorCategory, &QRadioButton::clicked, this, [this]() {
        m_state->setColorMode(ColorMode::Category);
    });
    layout->addWidget(m_colorCategory);

    m_colorSize = new QRadioButton;
    connect(m_colorSize, &QRadioButton::clicked, this, [this]() {
        m_state->setColorMode(ColorMode::Size);
    });
    layout->addWidget(m_colorSize);

    m_colorRandom = new QRadioButton;
    connect(m_colorRandom, &QRadioButton::clicked, this, [this]() {
        m_state->setColorMode(ColorMode::Random);
    });
    layout->addWidget(m_colorRandom);

    layout->addSpacing(8);

    // Separator
    auto* sep = new QFrame;
    sep->setFrameShape(QFrame::HLine);
    sep->setStyleSheet("color: #2A2A3E;");
    layout->addWidget(sep);

    layout->addSpacing(4);

    // Dev mode
    m_devModeCheck = new QCheckBox("Dev Mode");
    connect(m_devModeCheck, &QCheckBox::clicked, this, [this]() { m_state->toggleDevMode(); });
    layout->addWidget(m_devModeCheck);

    m_devModeDesc = new QLabel("Auto-saves scan data after each scan. Use \"Load Scan\" in toolbar to reload without rescanning.");
    m_devModeDesc->setStyleSheet("font-size: 11px; color: rgba(224,224,224,0.5);");
    m_devModeDesc->setWordWrap(true);
    m_devModeDesc->hide();
    layout->addWidget(m_devModeDesc);

    outerLayout->addWidget(container);

    connect(m_state, &AppState::stateChanged, this, &SettingsDialog::onStateChanged);
    connect(m_state, &AppState::languageChanged, this, &SettingsDialog::onLanguageChanged);

    updateTexts();
    updateSelection();
}

void SettingsDialog::onStateChanged() {
    updateSelection();
}

void SettingsDialog::onLanguageChanged() {
    updateTexts();
}

void SettingsDialog::updateTexts() {
    auto& s = Strings::instance();
    m_titleLabel->setText(s.t("settings.title"));
    m_langLabel->setText(s.t("settings.language"));
    m_colorLabel->setText(s.t("settings.chart_coloring"));
    m_colorCategory->setText(s.t("settings.color_by_file_type"));
    m_colorSize->setText(s.t("settings.color_by_size"));
    m_colorRandom->setText(s.t("settings.color_random"));
}

void SettingsDialog::updateSelection() {
    m_langEn->setChecked(m_state->language() == "en");
    m_langRu->setChecked(m_state->language() == "ru");

    m_colorCategory->setChecked(m_state->colorMode() == ColorMode::Category);
    m_colorSize->setChecked(m_state->colorMode() == ColorMode::Size);
    m_colorRandom->setChecked(m_state->colorMode() == ColorMode::Random);

    m_devModeCheck->setChecked(m_state->devMode());
    m_devModeDesc->setVisible(m_state->devMode());
}
