#pragma once
#include "win.h"
namespace spindle {
/// Where the desktop's own icons are, on the screen. Asks Explorer, so not for the main thread. Empty if they are hidden.
std::vector<RECT> desktopIcons();
/// Where the taskbars are.
std::vector<RECT> taskbars();
}
