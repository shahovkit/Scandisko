#include "ui/controls/item_menu.h"
#include "i18n/strings.h"
#include "ui/style/icons.h"
#include "ui/style/theme.h"
#include <QGuiApplication>
#include <QLabel>
#include <QPainter>
#include <QScreen>
#include <QVBoxLayout>

namespace {
const QColor MenuBg(0x14, 0x19, 0x23);
const QColor MenuBorder(0x2A, 0x32, 0x42);
const QColor MenuDivider(0x22, 0x29, 0x37);
const QColor RowHover(0x1F, 0x26, 0x35);
const QColor DangerHover(0x2A, 0x1A, 0x1F);

QWidget* divider() {
    auto* line = new QWidget;
    line->setFixedHeight(1);
    line->setAutoFillBackground(true);
    QPalette pal = line->palette();
    pal.setColor(QPalette::Window, MenuDivider);
    line->setPalette(pal);
    return line;
}
} // namespace

ItemMenu::ItemMenu(QWidget* parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint) {
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedWidth(220);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(5, 5, 5, 5);
    layout->setSpacing(0);

    auto* header = new QWidget;
    auto* hl = new QVBoxLayout(header);
    hl->setContentsMargins(10, 6, 10, 8);
    hl->setSpacing(1);
    m_name = new QLabel;
    m_name->setFont(Theme::font(13, QFont::DemiBold));
    m_name->setStyleSheet(QStringLiteral("color: #E6EAF2;"));
    m_sizes = new QLabel;
    m_sizes->setFont(Theme::font(12));
    m_sizes->setStyleSheet(QStringLiteral("color: #9AA4B5;"));
    hl->addWidget(m_name);
    hl->addWidget(m_sizes);
    layout->addWidget(header);
    layout->addWidget(divider());
    layout->addSpacing(4);

    auto* show = m_show = new MenuRow(Icon::External, false);
    auto* copy = m_copy = new MenuRow(Icon::Copy, false);
    auto* trash = m_trash = new MenuRow(Icon::Trash, false);
    auto* del = m_delete = new MenuRow(Icon::TrashX, true);
    layout->addWidget(show);
    layout->addWidget(copy);
    m_deleteDivider = new QWidget;
    auto* dl = new QVBoxLayout(m_deleteDivider);
    dl->setContentsMargins(0, 4, 0, 4);
    dl->addWidget(divider());
    layout->addWidget(m_deleteDivider);
    layout->addWidget(trash);
    layout->addWidget(del);

    connect(show, &QAbstractButton::clicked, this, [this] {
        hide();
        emit showInExplorer();
    });
    connect(copy, &QAbstractButton::clicked, this, [this] {
        hide();
        emit copyPath();
    });
    connect(trash, &QAbstractButton::clicked, this, [this] {
        hide();
        emit trashRequested();
    });
    connect(del, &QAbstractButton::clicked, this, [this] {
        hide();
        emit deletePermanentlyRequested();
    });
}

void ItemMenu::popup(const QString& name, const QString& sizeLine, const QPoint& globalPos) {
    m_name->setText(m_name->fontMetrics().elidedText(name, Qt::ElideMiddle, 190));
    m_name->setToolTip(name);
    m_sizes->setText(sizeLine);
    auto& s = Strings::instance();
    // Named after the platform's file manager (see AppState::openInExplorer()).
#if defined(Q_OS_WIN)
    m_show->setText(s.t("actions.show_in_explorer"));
#elif defined(Q_OS_MACOS)
    m_show->setText(s.t("actions.show_in_finder"));
#else
    m_show->setText(s.t("actions.show_in_file_manager"));
#endif
    m_copy->setText(s.t("actions.copy_path"));
    m_trash->setText(s.t("actions.delete"));
    m_trash->setToolTip(s.t("actions.delete_tip"));
    m_delete->setText(s.t("actions.delete_permanently"));
    adjustSize();

    QPoint pos = globalPos;
    if (QScreen* screen = QGuiApplication::screenAt(globalPos)) {
        const QRect area = screen->availableGeometry();
        if (pos.x() + width() > area.right()) pos.rx() = globalPos.x() - width();
        if (pos.y() + height() > area.bottom()) pos.ry() = globalPos.y() - height();
    }
    move(pos);
    show();
}

void ItemMenu::setDeleteVisible(bool visible) {
    m_deleteDivider->setVisible(visible);
    m_trash->setVisible(visible);
    m_delete->setVisible(visible);
}

void ItemMenu::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(MenuBorder, 1));
    p.setBrush(MenuBg);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
}

void ItemMenu::hideEvent(QHideEvent* e) {
    QWidget::hideEvent(e);
    emit closed();
}

// --- MenuRow ---

MenuRow::MenuRow(Icon icon, bool danger, QWidget* parent)
    : QAbstractButton(parent),
      m_icon(icon),
      m_danger(danger) {
    setFont(Theme::font(13));
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
}

QSize MenuRow::sizeHint() const {
    return {200, 32};
}

void MenuRow::enterEvent(QEnterEvent* e) {
    m_hover = true;
    update();
    QAbstractButton::enterEvent(e);
}

void MenuRow::leaveEvent(QEvent* e) {
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(e);
}

void MenuRow::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (m_hover) {
        p.setPen(Qt::NoPen);
        p.setBrush(m_danger ? DangerHover : RowHover);
        p.drawRoundedRect(rect(), 6, 6);
    }
    const QColor fg = m_danger ? Theme::Danger : Theme::Text;
    Icons::paint(p, m_icon, QRectF(10, (height() - 14) / 2.0, 14, 14), fg, 1.9);
    p.setPen(fg);
    p.setFont(font());
    p.drawText(QRectF(34, 0, width() - 40, height()), Qt::AlignVCenter | Qt::AlignLeft, text());
}
