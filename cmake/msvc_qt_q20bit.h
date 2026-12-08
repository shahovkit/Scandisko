// Force-included first into every MSVC translation unit (see CompilerWarnings.cmake).
//
// Qt's q20bit.h has an `if constexpr` branch that returns before the line after it,
// so MSVC reports C4702 (unreachable code) at q20bit.h(131) when built against the
// static Qt. C4702 comes from the optimizer, which ignores /external:W0, so the
// warning would break /WX in a file we don't own. Including the header once here,
// with C4702 off for its lines only, leaves the warning on for our own code.
#pragma once

#pragma warning(push)
#pragma warning(disable : 4702)
#include <QtCore/q20bit.h>
#pragma warning(pop)
