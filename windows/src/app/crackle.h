#pragma once
#include "win.h"
#include "../core/needle.h"
namespace spindle {
/// Lets the arm be clicked. The picture lies behind the desktop's icons, where no click arrives, so this is a window in the shape of the arm among them, too faint to see.
/// Every app's window is over it, and it never takes the keyboard.
class NeedleButton {
public:
    std::function<void()> onClick;
    ~NeedleButton() { close(); }
    /// `holder` is the window that holds the icons, and `r` is on the screen.
    void place(HWND holder, const std::string& room, bool down, RECT r);
    void close();
private:
    HWND hwnd = nullptr, parent = nullptr; std::string shaped;
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
};
/// The sound of the needle landing. Windows reads it from the program when it is needed and lets it go afterwards.
void playCrackle();
void stopCrackle();
}
