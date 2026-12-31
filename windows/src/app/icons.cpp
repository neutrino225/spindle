#include "icons.h"
#include <exdisp.h>
#include <objbase.h>
#include <servprov.h>
#include <shlobj.h>

namespace spindle {
/// The list Explorer keeps the icons in. The shell itself refuses to say on a background thread.
static HWND iconList() {
    auto in = [](HWND w) { HWND v = w ? FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr) : nullptr; return v ? FindWindowExW(v, nullptr, L"SysListView32", nullptr) : nullptr; };
    if (HWND l = in(FindWindowW(L"Progman", nullptr))) return l;
    for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, L"WorkerW", nullptr));) if (HWND l = in(w)) return l;
    return nullptr;
}
std::vector<RECT> desktopIcons() {
    std::vector<RECT> all; Com<IShellWindows> w; Com<IDispatch> d; Com<IServiceProvider> s; Com<IShellBrowser> b; Com<IShellView> v; Com<IFolderView> f; Com<IEnumIDList> e; long unused = 0;
    VARIANT where{}, nothing{}; where.vt = VT_I4; where.lVal = CSIDL_DESKTOP;
    if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, __uuidof(IShellWindows), w.any())) || w->FindWindowSW(&where, &nothing, SWC_DESKTOP, &unused, SWFO_NEEDDISPATCH, d.put()) != S_OK || !d) return all;
    if (FAILED(d->QueryInterface(IID_IServiceProvider, s.any())) || FAILED(s->QueryService(SID_STopLevelBrowser, IID_IShellBrowser, b.any())) || FAILED(b->QueryActiveShellView(v.put())) || !v || FAILED(v->QueryInterface(IID_IFolderView, f.any()))) return all;
    HWND list = iconList(); POINT cell{}; if (!list || !IsWindowVisible(list) || FAILED(f->GetSpacing(&cell)) || FAILED(f->Items(SVGIO_ALLVIEW, IID_IEnumIDList, e.any())) || !e) return all;
    for (PITEMID_CHILD i; all.size() < 1000 && e->Next(1, &i, nullptr) == S_OK; CoTaskMemFree(i)) if (POINT p; f->GetItemPosition(i, &p) == S_OK && ClientToScreen(list, &p)) all.push_back({p.x - cell.x / 5, p.y, p.x + cell.x * 4 / 5, p.y + cell.y});       // the picture, and the name below it
    return all;
}
std::vector<RECT> taskbars() {
    std::vector<RECT> all; for (auto* c : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd"}) for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, c, nullptr));) if (RECT r; IsWindowVisible(w) && GetWindowRect(w, &r)) all.push_back(r);
    return all;
}
}
