#pragma once
// Smooth shapes for the menu and the tray icon, and where everything in the menu goes.
#include "music.h"
#include "scene.h"

namespace spindle {
struct Colour { float r, g, b, a = 1; };
struct RectF { float x, y, w, h; RectF inset(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; } bool has(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; } };

/// Draws onto a picture. Positions are in pixels.
class Canvas {
public:
    explicit Canvas(Image& i) : im(i) {}
    void fill(Colour c);
    void round(RectF r, float radius, Colour c);
    void ring(RectF r, float radius, float width, Colour c);     // the line runs along the middle of the edge
    void disc(float x, float y, float r, Colour c);
    void line(float x0, float y0, float x1, float y1, float width, Colour c);
    void picture(const Image& p, RectF r, float radius);         // fills the box with the middle of the picture
private:
    Image& im;
    template <class D, class S> void paint(RectF area, D distance, S source);
};

/// The logo in one colour: a record and its arm, and a dot in the corner when there is a newer version.
Image trayIcon(int size, bool white, bool dot = false);

/// Colours of the menu, following Windows' own.
struct Theme {
    bool dark; Colour back, text, soft, faint, box, hover, press, line, accent;
    static Theme make(bool dark, Colour accent);
};

enum class Item { update, song, room, battery, lyrics, needle, bars, login, checking, automatic, visible, quit };
struct MenuRow { Item item; int index; RectF box; };      // in 96 dpi units
struct MenuLayout {
    static constexpr float width = 296;
    float height = 0; std::vector<MenuRow> rows; std::vector<float> lines;
    explicit MenuLayout(int rooms, bool update = false, bool automatic = false);
    /// Where the arrow keys go from a row. -1 is nowhere yet.
    enum class Key { up, down, left, right };
    int move(int from, Key k) const;
};
struct MenuState {
    std::optional<Track> track; Picture cover;
    std::vector<Room> rooms; std::vector<Picture> pictures; int room = 0;
    bool battery = false, lyrics = false, needle = false, bars = false, missing = false, login = false, checking = true, automatic = false, shown = true;      // missing: this song has no timed words
    std::string update;       // the newer version, if there is one
    bool updating = false, installs = false, offersAutomatic = false;       // installs: picking it updates right here, not on a web page
    int hot = -1, down = -1; bool keys = false;       // keys: show where the keyboard is
    std::string title() const, artist() const;
    std::string label(const MenuRow& r) const;
    std::string lyricsNote() const;
    bool isChecked(const MenuRow& r) const;
};
enum class Style { body, strong, small, smallStrong };
/// Letters are the only part Windows draws. The box is in pixels; text is cut with an ellipsis if it does not fit.
using Text = std::function<void(Image&, const std::string&, RectF box, Style, Colour, bool centre, bool right)>;
Image drawMenu(const MenuLayout& l, const MenuState& s, const Theme& t, float scale, const Text& text);

/// Puts the menu beside the tray icon and wholly inside the screen's free area.
Rect placeMenu(const Rect& icon, const Rect& work, int w, int h, int gap);
}
