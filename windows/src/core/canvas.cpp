#include "canvas.h"
#include <algorithm>
#include <cmath>

namespace spindle {
namespace { float roundDistance(float px, float py, RectF r, float rad) {
    rad = std::min(rad, std::min(r.w, r.h) / 2);
    float x = std::fabs(px - r.x - r.w / 2) - r.w / 2 + rad, y = std::fabs(py - r.y - r.h / 2) - r.h / 2 + rad;
    return std::hypot(std::max(x, 0.f), std::max(y, 0.f)) + std::min(std::max(x, y), 0.f) - rad;
} }

template <class D, class S> void Canvas::paint(RectF a, D distance, S source) {
    int x0 = std::max(0, int(std::floor(a.x - 1))), y0 = std::max(0, int(std::floor(a.y - 1))), x1 = std::min(im.w, int(std::ceil(a.x + a.w + 1))), y1 = std::min(im.h, int(std::ceil(a.y + a.h + 1)));
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        float k = std::clamp(0.5f - distance(x + 0.5f, y + 0.5f), 0.f, 1.f); if (k <= 0) continue;
        Colour c = source(x, y); k *= c.a; uint8_t* p = im.at(x, y); float v[4] = {c.b * 255, c.g * 255, c.r * 255, 255};
        for (int i = 0; i < 4; i++) p[i] = uint8_t(std::lround(v[i] * k + p[i] * (1 - k)));
    }
}
void Canvas::fill(Colour c) { for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) { uint8_t* p = im.at(x, y); p[0] = uint8_t(std::lround(c.b * 255)); p[1] = uint8_t(std::lround(c.g * 255)); p[2] = uint8_t(std::lround(c.r * 255)); p[3] = 255; } }
void Canvas::round(RectF r, float rad, Colour c) { paint(r, [&](float x, float y) { return roundDistance(x, y, r, rad); }, [&](int, int) { return c; }); }
void Canvas::ring(RectF r, float rad, float w, Colour c) { paint(r.inset(-w), [&](float x, float y) { return std::fabs(roundDistance(x, y, r, rad)) - w / 2; }, [&](int, int) { return c; }); }
void Canvas::disc(float cx, float cy, float r, Colour c) { round({cx - r, cy - r, 2 * r, 2 * r}, r, c); }
void Canvas::line(float ax, float ay, float bx, float by, float w, Colour c) {
    RectF a{std::min(ax, bx) - w, std::min(ay, by) - w, std::fabs(ax - bx) + 2 * w, std::fabs(ay - by) + 2 * w}; float dx = bx - ax, dy = by - ay, n = std::max(dx * dx + dy * dy, 1e-6f);
    paint(a, [&](float x, float y) { float t = std::clamp(((x - ax) * dx + (y - ay) * dy) / n, 0.f, 1.f); return std::hypot(x - ax - t * dx, y - ay - t * dy) - w / 2; }, [&](int, int) { return c; });
}
void Canvas::picture(const Image& p, RectF r, float rad) {
    int x0 = int(std::lround(r.x)), y0 = int(std::lround(r.y)), w = int(std::lround(r.w)), h = int(std::lround(r.h)); if (w < 1 || h < 1 || p.w < 1) return;
    Image f = fitted(p, w, h); RectF box{float(x0), float(y0), float(w), float(h)};
    paint(box, [&](float x, float y) { return roundDistance(x, y, box, rad); }, [&](int x, int y) {
        const uint8_t* q = f.at(std::clamp(x - x0, 0, w - 1), std::clamp(y - y0, 0, h - 1)); return Colour{q[2] / 255.f, q[1] / 255.f, q[0] / 255.f}; });
}

Image trayIcon(int size, bool white, bool dot) {
    Image i(size, size); Canvas c(i); float k = size / 18.f, v = white ? 1 : 0; Colour ink{v, v, v};
    c.ring({(7.4f - 5.9f) * k, (10.2f - 5.9f) * k, 11.8f * k, 11.8f * k}, 5.9f * k, 1.5f * k, ink); c.disc(7.4f * k, 10.2f * k, 1.7f * k, ink); c.disc(15.4f * k, 2.9f * k, 1.5f * k, ink);
    c.line(15.4f * k, 3 * k, 15.4f * k, 9.6f * k, 1.6f * k, ink); c.line(15.4f * k, 9.6f * k, 12.7f * k, 12.6f * k, 1.6f * k, ink);
    if (dot) {       // with a clear ring round it, so that it reads as a dot on any taskbar
        const float x = 14.6f * k, y = 14.6f * k; for (int v = 0; v < size; v++) for (int u = 0; u < size; u++) { float left = std::clamp(std::hypot(u + 0.5f - x, v + 0.5f - y) - 4.4f * k + 0.5f, 0.f, 1.f); uint8_t* p = i.at(u, v); for (int n = 0; n < 4; n++) p[n] = uint8_t(std::lround(p[n] * left)); }
        c.disc(x, y, 3 * k, ink);
    }
    return i;       // black or white, multiplied by alpha: see paint
}

Theme Theme::make(bool d, Colour accent) {
    float v = d ? 1 : 0;
    return {d, d ? Colour{0.173f, 0.173f, 0.173f} : Colour{0.976f, 0.976f, 0.976f}, d ? Colour{1, 1, 1} : Colour{0.106f, 0.106f, 0.106f}, d ? Colour{0.81f, 0.81f, 0.81f} : Colour{0.38f, 0.38f, 0.38f},
            {v, v, v, d ? 0.36f : 0.30f}, {v, v, v, d ? 0.08f : 0.06f}, {v, v, v, d ? 0.06f : 0.04f}, {v, v, v, d ? 0.04f : 0.025f}, {v, v, v, d ? 0.09f : 0.08f}, accent};
}

MenuLayout::MenuLayout(int n, bool update, bool automatic, bool records) {
    const float side = 12, gap = 6; float y = 4;
    auto line = [&] { lines.push_back(y + 4); y += 9; };
    auto row = [&](Item i, float h = 34) { rows.push_back({i, 0, {4, y, width - 8, h}}); y += h; };
    if (update) { row(Item::update); line(); }
    rows.push_back({Item::song, 0, {4, y, width - 8, 64}}); y += 64;
    if (n > 1) {
        int across = std::min(3, n); float w = std::floor((width - 2 * side - gap * (across - 1)) / across), h = std::round(w * 9 / 14) + 26;
        for (int i = 0; i < n; i++) rows.push_back({Item::room, i, {side + (i % 3) * (w + gap), y + 2 + (i / 3) * (h + gap), w, h}});
        y += 2 + ((n + 2) / 3) * (h + gap);
    }
    line(); row(Item::send); if (records) row(Item::records);
    line(); row(Item::battery); row(Item::lyrics, 50); row(Item::needle); row(Item::bars); row(Item::login); if (automatic) row(Item::automatic);
    line(); row(Item::checking); row(Item::visible); row(Item::quit); height = y + 4;
}
MenuLayout MenuLayout::page(int n, bool more) {
    MenuLayout l(0); l.rows.clear(); l.lines.clear(); float y = 4; auto line = [&] { l.lines.push_back(y + 4); y += 9; };
    l.rows.push_back({Item::back, 0, {4, y, width - 8, 34}}); y += 34; line();
    for (int i = 0; i < n; i++) { l.rows.push_back({Item::record, i, {4, y, width - 48, 50}}); l.rows.push_back({Item::discard, i, {width - 42, y, 38, 50}}); y += 50; }
    if (more) { line(); l.rows.push_back({Item::older, 0, {4, y, width - 8, 34}}); y += 34; }
    l.height = y + 4; return l;
}
int MenuLayout::move(int from, Key k) const {
    std::vector<int> stops; for (int i = 0; i < int(rows.size()); i++) if (rows[i].item != Item::song) stops.push_back(i);
    if (from < 0 || rows[from].item == Item::song) return k == Key::up ? stops.back() : stops.front();
    int at = int(std::find(stops.begin(), stops.end(), from) - stops.begin()), n = int(stops.size()), rooms = 0, first = rows[stops[0]].item == Item::update;      // where the rooms begin
    for (int s : stops) rooms += rows[s].item == Item::room;
    if (k == Key::right && rows[from].item == Item::record) return from + 1;       // from a record to what throws it away, and back
    if (k == Key::left && rows[from].item == Item::discard) return from - 1;
    if (k == Key::left || k == Key::right) return rows[from].item != Item::room ? from : stops[first + (at - first + (k == Key::left ? rooms - 1 : 1)) % rooms];
    if (rows[from].item != Item::room) { int to = at + (k == Key::down ? 1 : n - 1); return to < n ? stops[to] : to == n ? stops[0] : stops[to % n]; }
    int to = at - first + (k == Key::down ? 3 : -3);
    if (k == Key::down) return stops[(first + std::min(to, rooms)) % n];
    return stops[(first + std::max(to, -1) + n) % n];
}

bool isSwitch(Item i) { return i == Item::battery || i == Item::lyrics || i == Item::needle || i == Item::bars || i == Item::login || i == Item::automatic; }
bool staysOpen(Item i) { return isSwitch(i) || i == Item::checking || i == Item::update; }
std::string MenuState::title() const { return !track ? "Nothing playing" : track->title.empty() ? track->album : track->title; }
std::string MenuState::artist() const { return track ? track->artist : "Try Spotify or Apple Music"; }
std::string MenuState::label(const MenuRow& r) const {
    switch (r.item) {
    case Item::update: return (updating ? "Updating to Spindle " : "Update to Spindle ") + update + (updating || !installs ? "…" : "");
    case Item::song: return artist().empty() ? title() : title() + ", " + artist();
    case Item::room: return rooms[r.index].title();
    case Item::send: return "Send This Record…";
    case Item::records: case Item::back: return "Records for You";
    case Item::record: return kept(r).record.title + (about(kept(r).record).empty() ? "" : ", " + about(kept(r).record));
    case Item::discard: return "Throw Away " + kept(r).record.title;
    case Item::older: return first + MenuLayout::onPage < int(records.size()) ? "Older Records" : "Newest Records";
    case Item::battery: return "Keep Spinning on Battery";
    case Item::lyrics: return "Show Lyrics";
    case Item::needle: return "Needle Drop Sound";
    case Item::bars: return "Show Visualizer";
    case Item::login: return "Open at Login";
    case Item::checking: switch (check) {
        case Check::asking: return "Checking for Updates…";
        case Check::current: return "Spindle Is Up to Date";
        case Check::failed: return "Couldn’t Check, Try Again";
        case Check::fetching: return "Downloading Spindle " + update + "…" + (percent < 0 ? "" : " " + std::to_string(percent) + "%");
        case Check::placing: return "Installing Spindle " + update + "…";
        case Check::open: return "Show the Installer";
        default: return "Check for Updates";
    }
    case Item::automatic: return "Install Updates Automatically";
    case Item::visible: return shown ? "Hide Spindle" : "Show Spindle";
    default: return "Quit Spindle";
    }
}

std::string MenuState::about(const Record& r) const { return r.artist + (r.artist.empty() || r.from.empty() ? "" : ", ") + (r.from.empty() ? "" : "from " + r.from); }
std::string MenuState::lyricsNote() const { return missing ? "No timed lyrics found for this song" : "Looks up each song on lrclib.net"; }
bool MenuState::isChecked(const MenuRow& r) const { return r.item == Item::room ? r.index == room : r.item == Item::battery ? battery : r.item == Item::lyrics ? lyrics : r.item == Item::needle ? needle : r.item == Item::bars ? bars : r.item == Item::login ? login : r.item == Item::automatic && automatic; }

Image drawMenu(const MenuLayout& l, const MenuState& s, const Theme& t, float k, const Text& text) {
    Image im(int(std::lround(MenuLayout::width * k)), int(std::lround(l.height * k))); Canvas c(im); c.fill(t.back);
    auto px = [&](RectF r) { return RectF{r.x * k, r.y * k, r.w * k, r.h * k}; };
    for (float y : l.lines) c.round({0, std::floor(y * k), float(im.w), std::max(1.f, std::round(k))}, 0, t.line);
    for (int i = 0; i < int(l.rows.size()); i++) {
        const MenuRow& r = l.rows[i]; const RectF& b = r.box; bool hot = s.hot == i, down = s.down == i; std::string name = s.label(r);
        if (r.item == Item::song) {
            RectF box = px({b.x + 10, b.y + 9, 46, 46}); c.round(box, 6 * k, t.box);
            if (s.track && s.cover) c.picture(*s.cover, box, 6 * k);
            else { float x = box.x + box.w / 2, y = box.y + box.h / 2; c.ring({x - 13.5f * k, y - 13.5f * k, 27 * k, 27 * k}, 13.5f * k, 1.5f * k, t.faint); c.disc(x, y, 4 * k, t.faint); }
            float x = b.x + 68, w = b.w - 80; bool one = s.artist().empty();
            text(im, s.title(), px({x, b.y + (one ? 22 : 12), w, 20}), Style::strong, t.text, false, false);
            if (!one) text(im, s.artist(), px({x, b.y + 32, w, 18}), Style::small, t.soft, false, false);
        } else if (r.item == Item::room) {
            RectF box = px({b.x + 3, b.y + 3, b.w - 6, b.h - 26}); bool on = s.room == r.index; c.round(box, 6 * k, t.box);
            if (r.index < int(s.pictures.size()) && s.pictures[r.index]) c.picture(*s.pictures[r.index], box, 6 * k);
            if (on || hot) c.ring(box.inset(-2 * k), 8 * k, 2 * k, on ? t.accent : t.faint);
            if (hot && s.keys) c.ring(box.inset(1 * k), 5 * k, 2 * k, t.text);
            text(im, name, px({b.x, b.y + b.h - 20, b.w, 18}), on ? Style::smallStrong : Style::small, on || hot ? t.text : t.soft, true, false);
        } else if (r.item == Item::record || r.item == Item::discard) {
            if (hot || down) c.round(px(b), 4 * k, down ? t.press : t.hover);
            if (hot && s.keys) c.ring(px(b).inset(1 * k), 3 * k, 2 * k, t.text);
            if (r.item == Item::discard) { float x = (b.x + b.w / 2) * k, y = (b.y + b.h / 2) * k, d = 4.2f * k; Colour q = hot ? t.text : t.faint; c.line(x - d, y - d, x + d, y + d, 1.4f * k, q); c.line(x - d, y + d, x + d, y - d, 1.4f * k, q); continue; }
            auto& one = s.kept(r); std::string about = s.about(one.record); if (one.isNew) c.disc((b.x + 17) * k, (b.y + 25) * k, 3.5f * k, t.accent);
            text(im, one.record.title, px({b.x + 34, b.y + (about.empty() ? 15 : 6), b.w - 40, 20}), one.isNew ? Style::strong : Style::body, t.text, false, false);
            if (!about.empty()) text(im, about, px({b.x + 34, b.y + 26, b.w - 40, 18}), Style::small, t.soft, false, false);
        } else {
            bool off = s.isOff(r); if ((hot || down) && !off) c.round(px(b), 4 * k, down ? t.press : t.hover);
            if (hot && s.keys) c.ring(px(b).inset(1 * k), 3 * k, 2 * k, t.text);
            if (r.item == Item::update) c.disc((b.x + 17) * k, (b.y + 17) * k, 3.5f * k, off ? t.faint : t.accent);      // the same dot as on the icon by the clock
            if (s.isChecked(r)) {
                float x = (b.x + 12) * k, y = (b.y + 17) * k; c.line(x, y, x + 3.6f * k, y + 3.8f * k, 1.4f * k, t.text); c.line(x + 3.6f * k, y + 3.8f * k, x + 10.6f * k, y - 4.2f * k, 1.4f * k, t.text);
            }
            bool two = r.item == Item::lyrics; text(im, name, px({b.x + 34, b.y + (two ? 6 : 0), b.w - 74, two ? 20 : b.h}), r.item == Item::back ? Style::strong : Style::body, off ? t.faint : t.text, false, false);
            if (r.item == Item::back) { float x = (b.x + 15) * k, y = (b.y + 17) * k, d = 4 * k; c.line(x + d, y - d, x, y, 1.4f * k, t.text); c.line(x, y, x + d, y + d, 1.4f * k, t.text); }
            if (r.item == Item::records) { float x = (b.x + b.w - 18) * k, y = (b.y + 17) * k, d = 3.6f * k; c.line(x, y - d, x + d, y, 1.4f * k, t.soft); c.line(x + d, y, x, y + d, 1.4f * k, t.soft); if (s.fresh) { c.disc((b.x + 17) * k, (b.y + 17) * k, 3.5f * k, t.accent); text(im, std::to_string(s.fresh) + " new", px({b.x + b.w - 90, b.y, 60, b.h}), Style::small, t.soft, false, true); } }
            if (two) text(im, s.lyricsNote(), px({b.x + 34, b.y + 26, b.w - 42, 18}), Style::small, t.soft, false, false);
            if (r.item == Item::visible || r.item == Item::quit) text(im, r.item == Item::quit ? "Q" : "H", px({b.x + b.w - 40, b.y, 28, b.h}), Style::small, t.soft, false, true);
        }
    }
    return im;
}

Rect placeMenu(const Rect& icon, const Rect& work, int w, int h, int gap) {
    int cx = (icon.x0 + icon.x1) / 2, cy = (icon.y0 + icon.y1) / 2, x = cx - w / 2, y = cy - h / 2;
    if (cy >= work.y1) y = work.y1 - h - gap; else if (cy < work.y0) y = work.y0 + gap;            // taskbar below or above
    else if (cx >= work.x1) x = work.x1 - w - gap; else if (cx < work.x0) x = work.x0 + gap;       // or at a side
    else y = icon.y0 - h - gap < work.y0 ? icon.y1 + gap : icon.y0 - h - gap;                      // or in the pop-up with hidden icons
    x = std::max(work.x0 + gap, std::min(x, work.x1 - w - gap)); y = std::max(work.y0 + gap, std::min(y, work.y1 - h - gap));
    return {x, y, x + w, y + h};
}
}
