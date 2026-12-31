#include "win.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <map>

namespace spindle {
HWND mainWindow = nullptr;

std::wstring wide(const std::string& s) {
    std::wstring w(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size())); return w;
}
std::string narrow(const wchar_t* s, int n) {
    if (!s) return "";
    if (n < 0) n = lstrlenW(s);
    std::string o(WideCharToMultiByte(CP_UTF8, 0, s, n, nullptr, 0, nullptr, nullptr), 0);
    WideCharToMultiByte(CP_UTF8, 0, s, n, o.data(), int(o.size()), nullptr, nullptr); return o;
}

void post(std::function<void()> f) {
    auto* p = new std::function<void()>(std::move(f));
    if (!PostMessageW(mainWindow, WM_RUN, 0, LPARAM(p))) delete p;
}
static std::map<UINT_PTR, std::function<void()>>& timers() { static std::map<UINT_PTR, std::function<void()>> t; return t; }
UINT_PTR later(int ms, std::function<void()> f, int slack) {
    static UINT_PTR next = 100; UINT_PTR id = ++next; timers()[id] = std::move(f);
    if (!SetCoalescableTimer(mainWindow, id, UINT(ms), nullptr, ULONG(slack ? slack : ms < 1000 ? 32 : 500))) SetTimer(mainWindow, id, UINT(ms), nullptr);
    return id;
}
void cancel(UINT_PTR& id) { if (id) { KillTimer(mainWindow, id); timers().erase(id); id = 0; } }
bool runPosted(const MSG& m) {
    if (m.hwnd != mainWindow) return false;
    if (m.message == WM_RUN) { std::unique_ptr<std::function<void()>> f(reinterpret_cast<std::function<void()>*>(m.lParam)); (*f)(); return true; }
    if (m.message == WM_TIMER) {
        KillTimer(m.hwnd, m.wParam); auto i = timers().find(m.wParam); if (i == timers().end()) return false;
        auto f = std::move(i->second); timers().erase(i); f(); return true;
    }
    return false;
}
void background(std::function<void()> f) {
    auto* p = new std::function<void()>(std::move(f));
    auto go = [](PTP_CALLBACK_INSTANCE i, void* c) { CallbackMayRunLong(i); std::unique_ptr<std::function<void()>> f(static_cast<std::function<void()>*>(c)); (*f)(); };
    if (!TrySubmitThreadpoolCallback(go, p, nullptr)) delete p;
}
void Strand::run(std::function<void()> f) {
    { std::lock_guard l(m); todo.push_back(std::move(f)); if (busy) return; busy = true; }
    background([this] { for (;;) { std::function<void()> f; { std::lock_guard l(m); if (todo.empty()) { busy = false; return; } f = std::move(todo.front()); todo.pop_front(); } f(); } });
}
static double frequency() { static double f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return double(q.QuadPart); }(); return f; }
double seconds() { LARGE_INTEGER q; QueryPerformanceCounter(&q); return double(q.QuadPart) / frequency(); }
LARGE_INTEGER ticks(double s) { LARGE_INTEGER q; q.QuadPart = LONGLONG(s * frequency()); return q; }

void note(const char* format, ...) {
    static const std::wstring path = [] { wchar_t b[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"SPINDLE_LOG", b, MAX_PATH); return std::wstring(b, n < MAX_PATH ? n : 0); }();
    if (path.empty()) return;
    char b[600]; int n = std::snprintf(b, sizeof b, "%.3f ", seconds()); va_list v; va_start(v, format); n += std::vsnprintf(b + n, sizeof b - n - 2, format, v); va_end(v);
    n = std::min(n, int(sizeof b) - 2); b[n++] = '\n';
    HANDLE f = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(f, b, DWORD(n), &w, nullptr); CloseHandle(f); }
}

/// With SPINDLE_LOG set, a crash leaves the places in the program that led to it, to look up in build/win/Spindle.map.
static LONG WINAPI crashed(EXCEPTION_POINTERS* e) {
    auto base = reinterpret_cast<DWORD64>(GetModuleHandleW(nullptr)); DWORD64 end = base + reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew)->OptionalHeader.SizeOfImage;
    note("crash %08lx at %llx, program at %llx, thread %lu", e->ExceptionRecord->ExceptionCode, e->ContextRecord->Rip, base, GetCurrentThreadId());
    NT_TIB* t = reinterpret_cast<NT_TIB*>(NtCurrentTeb()); int n = 0;
    for (auto* p = reinterpret_cast<DWORD64*>(e->ContextRecord->Rsp); p < t->StackBase && n < 24; p++) if (*p > base && *p < end) { note("  +%llx", *p - base); n++; }
    return EXCEPTION_CONTINUE_SEARCH;
}
void noteCrashes() { if (GetEnvironmentVariableW(L"SPINDLE_LOG", nullptr, 0)) SetUnhandledExceptionFilter(crashed); }

static const wchar_t* home = L"Software\\Spindle";
std::wstring setting(const wchar_t* name, const wchar_t* fallback) {
    wchar_t b[260]; DWORD n = sizeof b;
    return RegGetValueW(HKEY_CURRENT_USER, home, name, RRF_RT_REG_SZ, nullptr, b, &n) ? fallback : b;
}
void setSetting(const wchar_t* name, const std::wstring& v) { RegSetKeyValueW(HKEY_CURRENT_USER, home, name, REG_SZ, v.c_str(), DWORD((v.size() + 1) * sizeof(wchar_t))); }
DWORD readNumber(HKEY root, const wchar_t* key, const wchar_t* name, DWORD fallback) {
    DWORD v = 0, n = sizeof v; return RegGetValueW(root, key, name, RRF_RT_REG_DWORD, nullptr, &v, &n) ? fallback : v;
}
}
