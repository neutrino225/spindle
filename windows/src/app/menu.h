#pragma once
#include "win.h"
#include "../core/canvas.h"
namespace spindle {
Theme currentTheme();
bool taskbarIsLight();
/// The whole menu as one picture.
Image paintMenu(const MenuLayout& l, const MenuState& s, const Theme& t, float scale);

/// The menu that opens from the tray icon. Its rows are real Windows buttons, so the keyboard and screen readers work,
/// but they show pieces of one picture.
class Menu {
public:
    std::function<void(Item, int)> onPick;
    void open(MenuState s, const RECT& icon);
    /// Shows the switches as they are now, without opening again.
    void refresh(const std::function<void(MenuState&)>& read);
    void close();
    bool isOpen() const { return hwnd; }
    /// Just closed by the click that would open it again.
    bool justClosed() const { return !hwnd && GetTickCount64() - closedAt < 250; }
private:
    HWND hwnd = nullptr; std::vector<HWND> rows; std::unique_ptr<MenuLayout> layout; MenuState state; Theme theme{}; Image picture; float scale = 1; ULONGLONG closedAt = 0; bool tracking = false;
    void frame();
    void follow();
    void redraw();
    void pick(int i);
    static std::wstring spoken(const MenuState& s, const MenuRow& r);
    void light(int i, bool keys);
    LRESULT row(int i, HWND h, UINT m, WPARAM w, LPARAM l);
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK rowProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
};
}
