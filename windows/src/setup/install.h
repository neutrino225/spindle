#pragma once
#include "../app/win.h"
#include "../core/pack.h"
namespace spindle {
/// Where Spindle lives: this user's own programs folder, so no administrator is needed.
std::wstring programFolder();
bool isInstalled();
using Progress = std::function<void(float)>;
/// Both return what went wrong in plain words, or nothing. A failed install puts back what was there.
std::string install(const Pack& pack, const uint8_t* self, size_t selfSize, const std::string& version, const Progress& tell);
std::string uninstall(const Progress& tell);
bool openSpindle();
}
