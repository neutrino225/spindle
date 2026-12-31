#pragma once
#include "win.h"
#include "../core/lyrics.h"
namespace spindle {
/// Asks lrclib.net. Waits for the answer, so not for the main thread. Keeps nothing: no cookies, no cache, no open connection.
library::Reply askLibrary(const std::string& path);
}
