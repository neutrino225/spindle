#pragma once
#include "win.h"
#include "../core/updates.h"
namespace spindle {
/// Whether this Spindle was put here by its setup, which can then also put a newer one in its place.
bool canReplaceItself();
/// Fetches the new setup, checks that it is exactly the file GitHub described, and lets it work without a window. It closes this Spindle and opens the new one.
/// Only comes back if something went wrong, with what that was in plain words, on the main thread.
void installUpdate(const Updates::Found& f, const std::string& folder, std::function<void(std::string)> problem);
/// Removes the setup that brought this version.
void tidyUpdate(const std::string& folder);
}
