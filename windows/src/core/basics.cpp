#include "basics.h"
#include <algorithm>
#include <atomic>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace spindle {
std::function<const std::vector<uint8_t>*(const std::string&)> Mapped::elsewhere;
#ifdef _WIN32
static std::wstring wide(const std::string& s) {
    std::wstring w(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size())); return w;
}
Mapped::Mapped(const std::string& path) {
    if (elsewhere) if (auto* v = elsewhere(path)) { p = v->data(); n = v->size(); borrowed = true; return; }
    HANDLE f = CreateFileW(wide(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER size{};
    if (GetFileSizeEx(f, &size) && size.QuadPart > 0)
        if (HANDLE m = CreateFileMappingW(f, nullptr, PAGE_READONLY, 0, 0, nullptr)) {
            p = MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0); n = p ? size_t(size.QuadPart) : 0; CloseHandle(m);
        }
    CloseHandle(f);
}
Mapped::~Mapped() { if (p && !borrowed) UnmapViewOfFile(p); }
std::vector<std::string> listFolder(const std::string& path) {
    std::vector<std::string> out; WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileW(wide(path + "/*").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        std::wstring w = d.cFileName; std::string s(WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr), 0);
        WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr);
        if (s != "." && s != "..") out.push_back(s);
    } while (FindNextFileW(h, &d));
    FindClose(h); std::sort(out.begin(), out.end()); return out;
}
#else
Mapped::Mapped(const std::string& path) {
    if (elsewhere) if (auto* v = elsewhere(path)) { p = v->data(); n = v->size(); borrowed = true; return; }
    int f = open(path.c_str(), O_RDONLY); struct stat s;
    if (f < 0) return;
    if (!fstat(f, &s) && s.st_size > 0) { void* m = mmap(nullptr, size_t(s.st_size), PROT_READ, MAP_PRIVATE, f, 0); if (m != MAP_FAILED) { p = m; n = size_t(s.st_size); } }
    close(f);
}
Mapped::~Mapped() { if (p && !borrowed) munmap(const_cast<void*>(p), n); }
std::vector<std::string> listFolder(const std::string& path) {
    std::vector<std::string> out; DIR* d = opendir(path.c_str());
    if (!d) return out;
    while (dirent* e = readdir(d)) { std::string s = e->d_name; if (s != "." && s != "..") out.push_back(s); }
    closedir(d); std::sort(out.begin(), out.end()); return out;
}
#endif

std::string readFile(const std::string& path) { Mapped m(path); return m.size() ? std::string(static_cast<const char*>(m.data()), m.size()) : ""; }

void parallel(int count, const std::function<void(int)>& work) {
    int n = std::clamp(int(std::thread::hardware_concurrency()), 1, 4);
    std::atomic<int> next{0};
    auto run = [&] { for (int i; (i = next++) < count;) work(i); };
    std::vector<std::thread> t;
    for (int i = 1; i < n; i++) t.emplace_back(run);
    run();
    for (auto& x : t) x.join();
}

std::u32string decodeUtf8(const std::string& s) {
    std::u32string out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i++]; int more = c < 0x80 ? 0 : c >> 5 == 6 ? 1 : c >> 4 == 14 ? 2 : c >> 3 == 30 ? 3 : -1;
        if (more < 0) { out += U'\uFFFD'; continue; }
        char32_t v = more ? c & (0x3F >> more) : c;
        for (; more; more--) { if (i >= s.size() || (s[i] & 0xC0) != 0x80) { v = 0xFFFD; break; } v = v << 6 | (s[i++] & 0x3F); }
        out += v;
    }
    return out;
}
std::string encodeUtf8(const std::u32string& s) {
    std::string o;
    for (char32_t c : s) {
        if (c < 0x80) o += char(c);
        else if (c < 0x800) { o += char(0xC0 | c >> 6); o += char(0x80 | (c & 63)); }
        else if (c < 0x10000) { o += char(0xE0 | c >> 12); o += char(0x80 | (c >> 6 & 63)); o += char(0x80 | (c & 63)); }
        else { o += char(0xF0 | c >> 18); o += char(0x80 | (c >> 12 & 63)); o += char(0x80 | (c >> 6 & 63)); o += char(0x80 | (c & 63)); }
    }
    return o;
}
}
