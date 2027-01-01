#include "noteart.h"
#include "json.h"
#include <algorithm>
#include <cmath>

namespace spindle {
namespace {
constexpr double pi = 3.14159265358979323846;
bool joins(char32_t c) { return (c >= 0x590 && c <= 0x109F) || (c >= 0x1780 && c <= 0x17FF) || (c >= 0xFB1D && c <= 0xFEFF && c != 0xFE0F); }

struct Page {
    Box box; int frames, across; double fps; std::vector<std::vector<double>> points;
    static std::optional<Page> read(const SceneAssets& a) {
        auto j = Json::read(readFile(a.file("note.json"))); if (!j) return {};
        auto *r = j->get("rect"), *f = j->get("frames"), *s = j->get("fps"), *n = j->get("across"), *p = j->get("points"); if (!r || r->list.size() != 4 || !f || !s || !n || !p) return {};
        Page o{{int(r->list[0].number), 0, int(r->list[2].number), int(r->list[3].number)}, int(f->number), int(n->number), s->number, {}}; o.box.y = a.height - int(r->list[1].number) - o.box.h;
        for (auto& q : p->list) { auto& to = o.points.emplace_back(); for (auto& v : q.list) to.push_back(v.number); if (to.size() != size_t(2 * o.across * o.across)) return {}; }
        return o.frames > 0 && o.fps > 0 && o.across > 1 && o.box.w > 0 && o.box.h > 0 && o.points.size() >= size_t(o.frames) ? std::optional(std::move(o)) : std::nullopt;
    }
};

/// Bends the words with the paper, patch by patch from the top down, because the bottom rolls up in front.
void lay(const Mask& ink, Image& out, const std::vector<double>& p, int n) {
    struct Spot { float u = -1, v = -1; }; std::vector<Spot> place(size_t(out.w) * out.h); struct Corner { double x, y, u, v; };
    auto at = [&](int i, int j) { size_t k = 2 * size_t(j * n + i); return Corner{p[k], p[k + 1], double(i) / (n - 1), double(j) / (n - 1)}; };
    for (int j = 0; j < n - 1; j++) for (int i = 0; i < n - 1; i++) {
        Corner q[] = {at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)};
        for (auto [a, b, c] : {std::array{q[0], q[1], q[2]}, std::array{q[0], q[2], q[3]}}) {
            double area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y); if (std::fabs(area) < 1e-6) continue;
            int x0 = std::max(0, int(std::min({a.x, b.x, c.x}) - 0.5)), x1 = std::min(out.w - 1, int(std::max({a.x, b.x, c.x}) + 0.5)), y0 = std::max(0, int(std::min({a.y, b.y, c.y}) - 0.5)), y1 = std::min(out.h - 1, int(std::max({a.y, b.y, c.y}) + 0.5));
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
                double X = x + 0.5, Y = y + 0.5, f = ((X - a.x) * (c.y - a.y) - (c.x - a.x) * (Y - a.y)) / area, g = ((b.x - a.x) * (Y - a.y) - (X - a.x) * (b.y - a.y)) / area;
                if (f < -1e-6 || g < -1e-6 || f + g > 1.000001) continue;
                place[size_t(y) * out.w + x] = area < 0 ? Spot{} : Spot{float(a.u + f * (b.u - a.u) + g * (c.u - a.u)), float(a.v + f * (b.v - a.v) + g * (c.v - a.v))};      // the back has nothing on it
            }
        }
    }
    const float s = float(ink.w), blue[] = {58, 26, 17};
    for (size_t i = 0; i < place.size(); i++) {
        auto [pu, pv] = place[i]; if (pu < 0) continue;
        float u = pu + 0.003f * std::sin(pv * 23) + 0.0015f * std::sin(pv * 61), v = pv + 0.003f * std::sin(pu * 19 + 1) + 0.0015f * std::sin(pu * 53);      // no line is quite straight
        float x = std::clamp(u * s - 0.5f, 0.f, s - 1.001f), y = std::clamp(v * s - 0.5f, 0.f, s - 1.001f), f = x - std::floor(x), g = y - std::floor(y); const uint8_t* k = &ink.px[size_t(y) * ink.w + size_t(x)];
        float a = ((k[0] * (1 - f) + k[1] * f) * (1 - g) + (k[ink.w] * (1 - f) + k[ink.w + 1] * f) * g) / 255 * (0.90f + 0.10f * std::sin(u * 17 + v * 29)); if (a < 0.004f) continue;     // the pen does not press evenly
        uint8_t* to = &out.px[i * 4]; float light = to[2] / 255.f; for (int c = 0; c < 3; c++) to[c] = uint8_t(std::clamp(to[c] * (1 - a) + blue[c] * a * light, 0.f, float(to[3])));
    }
}
}

std::vector<std::string> NoteArt::pieces(const std::string& line) {
    std::u32string s = decodeUtf8(line); if (std::any_of(s.begin(), s.end(), joins)) return {line};
    std::vector<std::string> o; std::u32string one; int flags = 0;
    auto goesOn = [&](char32_t c) {
        if (one.empty()) return true;
        if (c >= 0x1F1E6 && c <= 0x1F1FF && flags == 1) return true;        // two of them make a flag
        return one.back() == 0x200D || c == 0x200D || (c >= 0x300 && c <= 0x36F) || (c >= 0x20D0 && c <= 0x20FF) || (c >= 0x3099 && c <= 0x309A) || (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0x1F3FB && c <= 0x1F3FF) || (c >= 0xE0020 && c <= 0xE007F);
    };
    for (char32_t c : s) { if (!goesOn(c)) { o.push_back(encodeUtf8(one)); one.clear(); flags = 0; } one += c; flags += c >= 0x1F1E6 && c <= 0x1F1FF; }
    if (!one.empty()) o.push_back(encodeUtf8(one));
    return o;
}

Mask NoteArt::write(const std::string& words, const std::string& from, int side, const Pen& pen) {
    Mask m(side, side); uint64_t seed = 5381; for (char c : words + from) seed = seed * 33 + uint8_t(c);
    seed |= 1; auto roll = [&] { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return double(seed % 10007) / 10007 - 0.5; };
    auto wide = [&](const std::string& s, double z) { double w = 0; for (auto& p : pieces(s)) w += pen.measure(p); return w / em * z; };       // in parts of the note
    /// `x` and `y` are where the writing starts, from the note's top left.
    auto put = [&](const std::string& s, double z, double x, double y, double tilt) {
        auto all = pieces(s); std::u32string u = decodeUtf8(s); bool joined = std::any_of(u.begin(), u.end(), joins); double at = x, drift = roll() * 0.008;
        for (size_t n = 0; n < all.size(); n++) {
            double k = z * (joined ? 1 : 1 + roll() * 0.10), w = pen.measure(all[n]) / em * k, up = tilt * (at - x) + (joined ? 0 : roll() * z * 0.07 + drift * std::sin(double(n) / 5));
            double turn = joined ? tilt : (roll() * -7 + 1.5) * pi / 180, lean = joined ? 0 : std::tan((4 - roll() * 5) * pi / 180), c = std::cos(turn), e = std::sin(turn), q = k * side / em;
            if (all[n] != " ") pen.write(m, all[n], {c * q, -e * q, (e - lean * c) * q, (c + lean * e) * q, at * side, (y - up) * side});
            at += w * (joined ? 1 : (1 + roll() * 0.07) * (all[n] == " " ? 0.9 : 0.985));
        }
    };
    double z = 0.155; std::vector<std::string> rows; LyricsPage p; p.letters = 1; p.h = 1;
    for (;; z *= 0.95) {       // breaks between words, and inside one only if it is too long for a whole row
        rows.clear(); std::string row; std::u32string s = decodeUtf8(words); std::vector<std::string> all(1);
        for (char32_t c : s) if (c == ' ') all.emplace_back(); else all.back() += encodeUtf8({c});
        for (auto& w : all) {
            if (w.empty()) continue;
            if (!row.empty() && wide(row + " " + w, z) <= 0.82) { row += " " + w; continue; }
            if (!row.empty()) rows.push_back(row);
            row.clear(); bool cut = decodeUtf8(w).size() > 12; for (auto& c : pieces(w)) { if (!row.empty() && cut && wide(row + c, z) > 0.82) { rows.push_back(row); row.clear(); } row += c; }
        }
        if (!row.empty()) rows.push_back(row);
        if (z < 0.04 || (double(rows.size()) * z * 1.02 <= (from.empty() ? 0.78 : 0.64) && std::all_of(rows.begin(), rows.end(), [&](auto& r) { return wide(r, z) <= 0.84; }))) break;
    }
    for (size_t n = 0; n < rows.size(); n++) { double x = 0.09 + std::max(0., roll() + 0.3) * 0.02; put(rows[n], z, x, 0.10 + z * (1.02 * double(n) + 0.95), 0.026 + roll() * 0.016); }
    if (!from.empty()) { double k = std::min(z, 0.145); while (wide(from, k) > 0.7 && k > 0.03) k *= 0.95; put(from, k, 0.90 - wide(from, k), 0.875, 0.05); }
    return m;
}

std::shared_ptr<const NotePictures> NoteArt::draw(const SceneAssets& a, const std::string& words, const std::string& from, int older, bool landing, const Read& read, const Pen& pen) {
    auto p = Page::read(a); if (!p) return nullptr;
    const int w = p->box.w, h = p->box.h, last = p->frames - 1; auto colour = read(a.file("note.jpg")), mask = read(a.file("note_mask.png"));
    if (!colour || !mask || colour->w != w || mask->w != w || colour->h != h * (p->frames + 2) || mask->h != colour->h) return nullptr;
    auto& end = p->points[size_t(last)]; const int n = p->across, e = 2 * (n - 1); Mask ink = write(words, from, int(std::lround(std::hypot(end[size_t(e)] - end[0], end[size_t(e) + 1] - end[1]) * 1.3)), pen);
    /// Lays some of them over each other.
    auto picture = [&](std::initializer_list<int> which) {
        Image o(w, h);
        for (int k : which) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int m = mask->at(x, k * h + y)[1]; if (!m) continue;
            const uint8_t* c = colour->at(x, k * h + y); uint8_t* to = o.at(x, y); for (int i = 0; i < 3; i++) to[i] = uint8_t(std::min(255, to[i] * (255 - m) / 255 + std::min(m, int(c[i]))));
            to[3] = uint8_t(std::min(255, to[3] * (255 - m) / 255 + m));
        }
        return o;
    };
    auto written = [&](int k) { Image i = picture({k}); lay(ink, i, p->points[size_t(k)], n); return i; };
    auto o = std::make_shared<NotePictures>(); o->box = p->box; o->fps = p->fps; o->top = std::make_shared<Image>(written(last));
    if (older > 1) o->under = std::make_shared<Image>(picture({p->frames + 1, p->frames})); else if (older == 1) o->under = std::make_shared<Image>(picture({p->frames}));
    if (landing) {       // side by side too, because no picture may be taller than the graphics card can hold
        o->frames = p->frames; o->across = 6; auto all = std::make_shared<Image>(w * 6, h * ((p->frames + 5) / 6));
        parallel(p->frames, [&](int k) { Image i = written(k); for (int y = 0; y < h; y++) std::copy_n(i.at(0, y), size_t(w) * 4, all->at(k % 6 * w, k / 6 * h + y)); });
        o->landing = all;
    }
    auto corner = [&](int i, int j) { size_t k = 2 * size_t(j * n + i); o->edge.push_back({end[k], end[k + 1]}); };
    for (int i = 0; i < n - 1; i++) corner(i, 0);
    for (int i = 0; i < n - 1; i++) corner(n - 1, i);
    for (int i = n - 1; i > 0; i--) corner(i, n - 1);
    for (int i = n - 1; i > 0; i--) corner(0, i);
    return o;
}
}
