#include "ui/controls/bar_frame.h"
#include "ui/style/theme.h"
#include <QFrame>
#include <QWidget>

QFrame* makeBarFrame(bool borderOnTop, QWidget* parent) {
    auto* bar = new QFrame(parent);
    bar->setObjectName(QStringLiteral("bar"));
    bar->setStyleSheet(Theme::barStyle(borderOnTop));
    return bar;
}

QWidget* makeBarSeparator(int height) {
    auto* sep = new QWidget;
    sep->setFixedSize(1, height);
    sep->setStyleSheet(QStringLiteral("background: %1;").arg(Theme::css(Theme::Separator)));
    return sep;
}
