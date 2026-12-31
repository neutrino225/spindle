#pragma once
#include "win.h"
namespace spindle {
/// The two places Spindle ever asks anything, both over HTTPS. These wait for the answer, so not for the main thread. They keep nothing: no cookies, no cache, no open connection.
Reply askLibrary(const std::string& path);      // lrclib.net, for lyrics
Reply askGitHub(const std::string& path);       // api.github.com, for newer versions
}
