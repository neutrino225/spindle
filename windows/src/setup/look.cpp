#include "look.h"
#include <algorithm>
#include <cmath>

namespace spindle {
SetupWords wordsFor(const SetupState& s) {
    std::string part = std::to_string(int(s.progress * 100)) + "%";
    switch (s.step) {
    case Step::ready: return {"Spindle", "A record player for your desktop.", "For your account only. Takes about 90 MB.", "Install", "Spindle"};
    case Step::update: return {"Update Spindle", "Your room and settings stay as they are.", "Version " + s.version, "Update", "Spindle"};
    case Step::working: return {"Installing Spindle", "Putting the rooms in place.", "", part, "Installing " + part};
    case Step::done: return {"It\xe2\x80\x99s on your desktop", "Play something in Spotify or Apple Music.", "Rooms and settings are in the record icon by the clock.", "Done", "Ready to play"};
    case Step::failed: { size_t i = s.problem.find(". "); bool two = i != std::string::npos; return {"That didn\xe2\x80\x99t work", two ? s.problem.substr(0, i + 1) : s.problem, two ? s.problem.substr(i + 2) : "", "Try Again", "Spindle"}; }
    case Step::remove: return {"Remove Spindle?", "This takes the app and its settings off this PC.", "Your music is not touched.", "Remove", "Spindle"};
    case Step::removing: return {"Removing Spindle", "Putting the record away.", "", part, "Spindle"};
    case Step::removed: return {"Spindle is gone", "Thanks for listening.", "", "Close", "Thanks for listening"};
    }
    return {};
}

static Colour hex(uint32_t c, float a = 1) { return {(c >> 16 & 255) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f, a}; }
/// Spindle's own record sleeve: the glow from the website, with a record rising out of it.
static Image sleeve() {
    const int n = 512; Image i(n, n); Canvas c(i); const std::pair<float, uint32_t> glow[] = {{0, 0xed7a64}, {.09f, 0xd8604c}, {.19f, 0xb04f3d}, {.30f, 0x7f372b}, {.43f, 0x4f2018}, {.57f, 0x1f0e0b}, {.76f, 0x0b0505}, {1.01f, 0x0b0505}};
    for (int y = 0; y < n; y++) {
        float t = 1 - (y + .5f) / n; int k = 0; while (glow[k + 1].first < t) k++;
        Colour a = hex(glow[k].second), b = hex(glow[k + 1].second); float f = (t - glow[k].first) / (glow[k + 1].first - glow[k].first); const float v[3] = {a.b + (b.b - a.b) * f, a.g + (b.g - a.g) * f, a.r + (b.r - a.r) * f};
        for (int x = 0; x < n; x++) { uint8_t* q = i.at(x, y); for (int m = 0; m < 3; m++) q[m] = uint8_t(v[m] * 255 + .5f); q[3] = 255; }
    }
    c.disc(256, 256, 168, hex(0x0b0505)); for (float r : {150.f, 131.f, 112.f, 93.f}) c.ring({256 - r, 256 - r, 2 * r, 2 * r}, r, 2, hex(0xf8ebe3, .16f));
    c.disc(256, 256, 62, hex(0xed7a64)); c.disc(256, 256, 9, hex(0xf8ebe3)); return i;
}
bool SetupScene::open(const std::string& room, const Reader& r, const SongDisplay::Smooth& sm) {
    kept.clear(); assets = SceneAssets::open(room); read = [this, r](const std::string& p) { auto i = kept.find(p); return i != kept.end() ? i->second : kept[p] = r(p); }; smooth = sm; if (!assets) return false;
    Compositor c(assets); const Image art = sleeve(); shown = {c.patch(Slot::now, &art), c.label(&art), c.patch(Slot::pile, nullptr), nullptr};
    Box d = assets->box("display"), l = assets->box("label"); int w = std::min(assets->width, assets->width * 8 / 10), h = w * int(SetupLayout::picture) / int(SetupLayout::width);
    int bottom = std::min(assets->height, d.y + d.h + assets->height / 10), mid = (d.x + d.w / 2 + l.x + l.w / 2) / 2;
    cut = {std::clamp(mid - w / 2, 0, assets->width - w), std::max(0, bottom - h), w, h}; say("Spindle"); return whole.w;
}
void SetupScene::arm(int i) { if (i != at) { at = i; draw(); } }
void SetupScene::say(const std::string& words) { if (!assets) return; Image d = SongDisplay::draw(Track{words, "", ""}, smooth); shown.display = Compositor(assets).patch(Slot::display, &d); draw(); }
void SetupScene::draw() { if (assets) if (Image i = compose(*assets, shown, at, 0, read); i.w) whole = std::move(i); }
Image SetupScene::view(int w, int h) const {
    if (!whole.w) return {};
    Image part(cut.w, cut.h); for (int y = 0; y < cut.h; y++) std::copy_n(whole.at(cut.x, cut.y + y), size_t(cut.w) * 4, part.at(0, y));
    return fitted(part, w, h);
}

Image drawSetup(const SetupState& s, const Image& room, bool dark, int w, float k, const std::function<void(Image&, const std::string&, RectF, float, bool, Colour, bool)>& text) {
    using L = SetupLayout; const Colour back = hex(dark ? 0x0b0505 : 0xf8ebe3), ink = hex(dark ? 0xf8ebe3 : 0x1f0e0b), soft = hex(dark ? 0xcdaea2 : 0x7f372b), ember = hex(0xed7a64), rust = hex(0x7f372b);
    Image o(w, int(std::lround(L::height * k))); Canvas c(o); c.fill(back);
    int high = int(std::lround(L::picture * k)), fade = int(110 * k);
    for (int y = 0; y < std::min(high, room.h); y++) {       // the room melts into the page
        float t = std::clamp(float(y - (high - fade)) / fade, 0.f, 1.f); t = t * t * (3 - 2 * t); const float b[3] = {back.b * 255, back.g * 255, back.r * 255};
        for (int x = 0; x < std::min(w, room.w); x++) { const uint8_t* p = room.at(x, y); uint8_t* q = o.at(x, y); for (int n = 0; n < 3; n++) q[n] = uint8_t(p[n] + (b[n] - p[n]) * t + .5f); q[3] = 255; }
    }
    auto at = [&](RectF r) { return RectF{r.x * k, r.y * k, r.w * k, r.h * k}; };
    auto t = wordsFor(s); bool busy = s.step == Step::working || s.step == Step::removing; RectF b = L::words;
    text(o, t.title, at({b.x, b.y, b.w, 42}), 30 * k, true, ink, false);
    text(o, t.line, at({b.x, b.y + 46, b.w, 24}), 15 * k, false, soft, false);
    if (!t.small.empty()) text(o, t.small, at({b.x, b.y + 70, b.w, 22}), 13 * k, false, soft, false);
    if (busy) {
        RectF line = at({b.x, b.y + 82, b.w - 24, 4}); c.round(line, line.h / 2, {ink.r, ink.g, ink.b, .16f});
        line.w = std::max(line.h, line.w * std::clamp(s.progress, 0.f, 1.f)); c.round(line, line.h / 2, dark ? ember : rust);
    }
    RectF p = at(L::button);
    if (s.focus && !busy) c.ring(p.inset(-3.5f * k), p.h / 2 + 3.5f * k, 2 * k, ink);
    c.round(p, p.h / 2, busy ? Colour{ink.r, ink.g, ink.b, .10f} : s.down || s.hot ? (dark ? ember : rust) : ink);
    text(o, t.button, p, 15 * k, true, busy ? ink : back, true); return o;
}
}
