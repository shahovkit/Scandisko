#pragma once

#include "core/file_types.h"
#include <QColor>
#include <QString>

// Base color of a key ("Aurora" palette of the design).
QColor keyColor(ColorKey key);

// Legend label (translated).
QString keyLabel(ColorKey key);
