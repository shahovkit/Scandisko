#include "ui/controls/caption_buttons.h"
#include "i18n/strings.h"
#include "ui/style/theme.h"
#include <QEvent>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QPainter>
#include <QToolTip>

namespace {

// Sizes and colors of Windows 11's caption buttons in dark mode.
constexpr int ButtonWidth = 46;
const QColor HoverFill{255, 255, 255, 15};
const QColor PressFill{255, 255, 255, 10};
const QColor CloseHover{0xC4, 0x2B, 0x1C};
const QColor ClosePress{0xC4, 0x2B, 0x1C, 230};
const QColor GlyphInactive{0x5A, 0x63, 0x75};
const QColor GlyphDisabled{0x3A, 0x44, 0x58};

QFont glyphFont() {
    // The icon font of the title bar: Windows 11's, else Windows 10's.
    static const QString family = QFontDatabase::hasFamily(QStringLiteral("Segoe Fluent Icons"))
        ? QStringLiteral("Segoe Fluent Icons")
        : QStringLiteral("Segoe MDL2 Assets");
    QFont f(family);
    f.setPixelSize(10);
    return f;
}

} // namespace

CaptionButtons::CaptionButtons(QWidget* parent) : QWidget(parent) {
    auto* l = new QHBoxLayout(this);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(0);
    auto* minimize = new CaptionButton(CaptionButton::Minimize);
    m_maximize = new CaptionButton(CaptionButton::Maximize);
    auto* close = new CaptionButton(CaptionButton::Close);
    l->addWidget(minimize);
    l->addWidget(m_maximize);
    l->addWidget(close);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

    connect(minimize, &QAbstractButton::clicked, this, [this] { window()->showMinimized(); });
    connect(m_maximize, &QAbstractButton::clicked, this,
            [this] { window()->isMaximized() ? window()->showNormal() : window()->showMaximized(); });
    connect(close, &QAbstractButton::clicked, this, [this] { window()->close(); });
}

void CaptionButtons::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    QWidget* w = window();
    m_maximize->setEnabled(w->windowFlags().testFlag(Qt::WindowMaximizeButtonHint));
    if (m_watched != w) {
        if (m_watched) m_watched->removeEventFilter(this);
        m_watched = w;
        w->installEventFilter(this);
    }
}

bool CaptionButtons::eventFilter(QObject* watched, QEvent* event) {
    // Maximize turns into restore and back.
    if (watched == m_watched && event->type() == QEvent::WindowStateChange) m_maximize->update();
    return QWidget::eventFilter(watched, event);
}

CaptionButton::CaptionButton(Kind kind, QWidget* parent) : QAbstractButton(parent), m_kind(kind) {
    setAttribute(Qt::WA_Hover);   // repaint on enter and leave
    setFocusPolicy(Qt::NoFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
}

QSize CaptionButton::sizeHint() const {
    return {ButtonWidth, 32};
}

bool CaptionButton::event(QEvent* event) {
    switch (event->type()) {
    case QEvent::ActivationChange:   // glyphs dim while the window is inactive
        update();
        break;
    case QEvent::ToolTip: {
        // Asked for each time, so it follows the language setting.
        const Strings& s = Strings::instance();
        const QString text = m_kind == Minimize ? s.t("window.minimize")
            : m_kind == Close                   ? s.t("window.close")
            : window()->isMaximized()           ? s.t("window.restore")
                                                : s.t("window.maximize");
        QToolTip::showText(static_cast<QHelpEvent*>(event)->globalPos(), text, this);
        return true;
    }
    default: break;
    }
    return QAbstractButton::event(event);
}

void CaptionButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    const bool hot = isEnabled() && underMouse();
    const bool pressed = hot && isDown();
    if (hot)
        p.fillRect(rect(),
                   m_kind == Close ? (pressed ? ClosePress : CloseHover) : (pressed ? PressFill : HoverFill));

    QColor glyph = Theme::Text;
    if (!isEnabled())
        glyph = GlyphDisabled;
    else if (m_kind == Close && hot)
        glyph = Theme::TextStrong;
    else if (!hot && !window()->isActiveWindow())
        glyph = GlyphInactive;

    QChar code;
    switch (m_kind) {
    case Minimize: code = QChar(0xE921); break;
    case Maximize: code = QChar(window()->isMaximized() ? 0xE923 : 0xE922); break;
    case Close: code = QChar(0xE8BB); break;
    }
    p.setFont(glyphFont());
    p.setPen(glyph);
    p.drawText(rect(), Qt::AlignCenter, QString(code));
}
