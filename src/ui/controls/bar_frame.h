#pragma once

class QFrame;
class QWidget;

// A toolbar or status bar: the bar color, with a border line on its top or
// bottom edge.
QFrame* makeBarFrame(bool borderOnTop, QWidget* parent = nullptr);

// The thin upright line between groups on a toolbar, `height` pixels tall.
QWidget* makeBarSeparator(int height);
