#pragma once
#include "win.h"
#include "../core/updates.h"
namespace spindle {
/// Whether this Spindle was put here by its setup, which can then also put a newer one in its place.
bool canReplaceItself();
/// What installUpdate says along the way, always on the main thread.
struct UpdateNews {
    std::function<void(int)> percent;              // of the download
    std::function<void()> opened;                  // the setup is running
    std::function<void(std::string)> over;         // nothing came of it: what went wrong in plain words, or nothing if the user closed the setup
};
/// Fetches the new setup, checks that it is exactly the file GitHub described, and opens it. It closes this Spindle and opens the new one:
/// once the user presses its button, or at once and without a window if `quiet`.
void installUpdate(const Updates::Found& f, const std::string& folder, bool quiet, UpdateNews news);
/// Brings the open setup to the front.
void showSetup();
/// Removes the setup that brought this version. False if it is still in use.
bool tidyUpdate(const std::string& folder);
}
