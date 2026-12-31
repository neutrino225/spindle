#pragma once
#include "win.h"
namespace spindle {
/// The two places Spindle ever asks anything, all over HTTPS. These wait for the answer, so not for the main thread. They keep nothing: no cookies, no cache, no open connection.
Reply askLibrary(const std::string& path);      // lrclib.net, for lyrics
Reply askGitHub(const std::string& path);       // api.github.com, for newer versions
/// A file from github.com, piece by piece until `take` says no. Returns the answer's number, or 0 if it did not all arrive.
int downloadGitHub(const std::string& path, const std::function<bool(const char*, size_t)>& take);
}
