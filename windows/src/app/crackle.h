#pragma once
#include "win.h"
#include "../core/needle.h"
namespace spindle {
/// Lets the arm, or a pile of notes, be clicked. The picture lies behind the desktop's icons, where no click arrives, so this is a window in the same shape among them, too faint to see.
/// Every app's window is over it, and it never takes the keyboard.
class NeedleButton {
public:
    std::function<void()> onClick;
    ~NeedleButton() { close(); }
    /// `holder` is the window that holds the icons, and `r` is on the screen.
    void place(HWND holder, const std::string& room, bool down, RECT r);
    /// The same over anything else, `edge` being its outline within `r`.
    void place(HWND holder, const wchar_t* says, const std::vector<POINT>& edge, RECT r);
    void close();
private:
    HWND hwnd = nullptr, parent = nullptr; std::string shaped;
    bool open(HWND holder, const wchar_t* kind, const wchar_t* says, int w, int h);
    void shape(const std::string& now, HRGN all);
    void show(HWND holder, RECT r);
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
};
/// The sound of the needle landing. Windows reads it from the program when it is needed and lets it go afterwards.
void playCrackle();
void stopCrackle();
}
