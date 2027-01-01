#include "crackle.h"
#include <mmsystem.h>
#include <cmath>

namespace spindle {
bool NeedleButton::open(HWND holder, const wchar_t* kind, const wchar_t* says, int w, int h) {
    if (hwnd && parent != holder) close();
    if (hwnd) return true;
    WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = kind; c.hCursor = LoadCursorW(nullptr, IDC_HAND); c.hbrBackground = HBRUSH(GetStockObject(BLACK_BRUSH)); RegisterClassW(&c);
    hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_NOPARENTNOTIFY, kind, says, WS_CHILD, 0, 0, w, h, holder, nullptr, c.hInstance, nullptr); if (!hwnd) { note("no window for clicks: %lu", GetLastError()); return false; }
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, LONG_PTR(this)); SetLayeredWindowAttributes(hwnd, 0, 1, LWA_ALPHA); parent = holder; shaped.clear(); return true;       // entirely clear windows get no clicks
}
void NeedleButton::shape(const std::string& now, HRGN all) { if (!SetWindowRgn(hwnd, all, FALSE)) DeleteObject(all); shaped = now; }
void NeedleButton::show(HWND holder, RECT r) { POINT p{r.left, r.top}; ScreenToClient(holder, &p); SetWindowPos(hwnd, HWND_TOP, p.x, p.y, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_SHOWWINDOW); }

void NeedleButton::place(HWND holder, const std::string& room, bool down, RECT r) {
    int w = r.right - r.left, h = r.bottom - r.top; auto s = holder && w > 0 && h > 0 ? NeedleShape::make(room, down, w, h) : std::nullopt; if (!s) { close(); return; }
    if (!open(holder, L"SpindleNeedle", L"Spindle needle", w, h)) return;
    std::string now = room + (down ? "1 " : "0 ") + std::to_string(w) + "x" + std::to_string(h);
    if (now != shaped) {
        double l = std::hypot(s->x1 - s->x0, s->y1 - s->y0), nx = -(s->y1 - s->y0) / l * s->thick / 2, ny = (s->x1 - s->x0) / l * s->thick / 2; auto at = [](double x, double y) { return POINT{LONG(std::lround(x)), LONG(std::lround(y))}; };
        POINT q[] = {at(s->x0 + nx, s->y0 + ny), at(s->x1 + nx, s->y1 + ny), at(s->x1 - nx, s->y1 - ny), at(s->x0 - nx, s->y0 - ny)};
        HRGN all = CreatePolygonRgn(q, 4, WINDING), head = CreateEllipticRgn(int(s->x1 - s->rx), int(s->y1 - s->ry), int(s->x1 + s->rx), int(s->y1 + s->ry)); CombineRgn(all, all, head, RGN_OR); DeleteObject(head);
        double c = s->thick / 2; HRGN pivot = CreateEllipticRgn(int(s->x0 - c), int(s->y0 - c), int(s->x0 + c) + 1, int(s->y0 + c) + 1); CombineRgn(all, all, pivot, RGN_OR); DeleteObject(pivot);       // the line has round ends
        shape(now, all);
    }
    show(holder, r);
}
void NeedleButton::place(HWND holder, const wchar_t* says, const std::vector<POINT>& edge, RECT r) {
    if (!holder || edge.size() < 3 || !open(holder, L"SpindleNote", says, r.right - r.left, r.bottom - r.top)) { close(); return; }
    std::string now; for (auto& p : edge) now += std::to_string(p.x) + "," + std::to_string(p.y) + " ";
    if (now != shaped) shape(now, CreatePolygonRgn(edge.data(), int(edge.size()), WINDING));
    show(holder, r);
}
void NeedleButton::close() { if (HWND h = std::exchange(hwnd, nullptr)) { SetWindowLongPtrW(h, GWLP_USERDATA, 0); DestroyWindow(h); } parent = nullptr; }
LRESULT CALLBACK NeedleButton::proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* b = reinterpret_cast<NeedleButton*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: return 0;
    case WM_LBUTTONUP: if (b && b->onClick) post([f = b->onClick] { f(); }); return 0;
    case WM_NCDESTROY: if (b && b->hwnd == h) { b->hwnd = nullptr; b->parent = nullptr; } break;      // Explorer closed and took it along
    }
    return DefWindowProcW(h, m, w, l);
}
void playCrackle() { BOOL ok = PlaySoundW(MAKEINTRESOURCEW(1), GetModuleHandleW(nullptr), SND_RESOURCE | SND_ASYNC | SND_NODEFAULT); note("needle: landing, heard %d", ok); }
void stopCrackle() { PlaySoundW(nullptr, nullptr, 0); }
}
