#pragma once
// Small helpers around Windows.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#undef WINVER
#define WINVER 0x0A00
#include <windows.h>
#include <unknwn.h>
#include "../core/basics.h"
#include <deque>
#include <mutex>
#include <utility>

namespace spindle {
/// Holds a COM object and lets it go.
template <class T> class Com {
public:
    Com() = default;
    Com(const Com& o) : p(o.p) { if (p) p->AddRef(); }
    Com(Com&& o) noexcept : p(std::exchange(o.p, nullptr)) {}
    ~Com() { reset(); }
    Com& operator=(Com o) noexcept { std::swap(p, o.p); return *this; }
    void reset() { if (auto q = std::exchange(p, nullptr)) q->Release(); }
    T* get() const { return p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p; }
    T** put() { reset(); return &p; }
    void** any() { return reinterpret_cast<void**>(put()); }
private:
    T* p = nullptr;
};

std::wstring wide(const std::string& s);
std::string narrow(const wchar_t* s, int n = -1);

/// Runs on the main thread, soon. Safe from any thread, and dropped once the app is closing.
void post(std::function<void()> f);
/// Runs once on the main thread after a while. Nothing wakes in between. `slack` is how late it may be, in thousandths of a second.
UINT_PTR later(int ms, std::function<void()> f, int slack = 0);
void cancel(UINT_PTR& id);
/// Runs on one of Windows' own worker threads, which go away when idle.
void background(std::function<void()> f);
/// Work that must happen one after another, off the main thread.
class Strand {
public:
    void run(std::function<void()> f);
private:
    std::mutex m; std::deque<std::function<void()>> todo; bool busy = false;
};
/// Seconds on the clock the compositor uses.
double seconds();
LARGE_INTEGER ticks(double seconds);

/// The hidden window that hears from Windows. Set by main.
extern HWND mainWindow;
constexpr UINT WM_RUN = WM_APP + 1, WM_TRAY = WM_APP + 2;
bool runPosted(const MSG& m);       // handles WM_RUN and timers

/// Writes to the file named by SPINDLE_LOG, if set.
void noteCrashes();
void note(const char* format, ...) __attribute__((format(printf, 1, 2)));

std::wstring setting(const wchar_t* name, const wchar_t* fallback = L"");
void setSetting(const wchar_t* name, const std::wstring& v);
DWORD readNumber(HKEY root, const wchar_t* key, const wchar_t* name, DWORD fallback);
}
