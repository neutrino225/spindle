#include "lyricsart.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace spindle {
using Area = LyricsPage::Area;
static double leading(const LyricsPage& p) { return p.finger ? 1.08 : 1.15; }

// MARK: where the words go

Area LyricsPage::room(const std::vector<Area>& things) const {
    auto size = [](const Area& r) { return r.w * r.h; }; auto meets = [](const Area& a, const Area& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }; const double gap = 40;
    if (std::none_of(things.begin(), things.end(), [&](auto& t) { return meets(t, area); })) return area;
    Area best{};
    for (auto& first : {area, spare.value_or(Area{})}) {
        Area r = first;
        for (auto& thing : things) {
            Area t{thing.x - gap, thing.y - gap, thing.w + 2 * gap, thing.h + 2 * gap}, low{}; if (!meets(t, r)) continue;
            for (Area c : {Area{r.x, r.y, t.x - r.x, r.h}, {t.x + t.w, r.y, r.x + r.w - t.x - t.w, r.h}, {r.x, r.y, r.w, t.y - r.y}, {r.x, t.y + t.h, r.w, r.y + r.h - t.y - t.h}}) if (c.w > 0 && c.h > 0 && size(c) > size(low)) low = c;
            r = low;
        }
        if (size(r) > size(best)) best = r;
    }
    return best.w >= letters * 3 && best.h * stretch >= letters ? best : area;       // covered all over: stay put
}

// MARK: rows

/// Writing that may break between any two signs.
static bool isPacked(char32_t c) { return (c >= 0x2E80 && c <= 0xA4CF) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFF00 && c <= 0xFFEF) || (c >= 0x20000 && c <= 0x3FFFF); }
/// Signs that never start a row, and marks that belong to the letter before.
static bool isClosing(char32_t c) { static const std::u32string all = U"、。，．！？：；）］｝」』】〉》ー々ぁぃぅぇぉっゃゅょァィゥェォッャュョ゛゜)]}!?,.:;"; return all.find(c) != std::u32string::npos; }
static bool isMark(char32_t c) { return (c >= 0x300 && c <= 0x36F) || (c >= 0x64B && c <= 0x65F) || (c >= 0x900 && c <= 0xDFF && ((c & 0x7F) < 4 || ((c & 0x7F) >= 0x3C && (c & 0x7F) <= 0x4D && (c & 0x7F) != 0x3D))) || (c >= 0x200C && c <= 0x200D) || (c >= 0xFE00 && c <= 0xFE0F); }

Fitted fitWords(const std::string& words, const LyricsPage& p, double w, double h, const std::function<double(const std::string&)>& measure) {
    struct Piece { std::u32string s; double wide, bare; };       // up to where a row may end; `bare` is without the space at its end
    std::u32string all = decodeUtf8(words); std::vector<Piece> pieces; if (all.empty()) return {};
    auto piece = [&](std::u32string s) { std::u32string b = s; while (!b.empty() && b.back() == ' ') b.pop_back(); double wide = measure(encodeUtf8(s)); pieces.push_back({std::move(s), wide, b.size() == all.size() ? wide : measure(encodeUtf8(b))}); };
    for (size_t i = 0, from = 0; i < all.size(); i++) {
        bool last = i + 1 == all.size(); char32_t c = all[i], n = last ? 0 : all[i + 1];
        if (last || (n != ' ' && (c == ' ' || (c == '-' && i > from) || ((isPacked(c) || isPacked(n)) && !isClosing(n) && !isMark(n) && c != U'「' && c != U'『' && c != U'（')))) { piece(all.substr(from, i + 1 - from)); from = i + 1; }
    }
    struct Rows { std::vector<std::u32string> rows; bool whole = true; };
    auto breaks = [&](double width) {
        Rows o; std::u32string row; double x = 0;
        auto end = [&] { while (!row.empty() && row.back() == ' ') row.pop_back(); if (!row.empty()) o.rows.push_back(row); row.clear(); x = 0; };
        for (auto& q : pieces) {
            if (x > 0 && x + q.bare > width) end();
            if (q.bare <= width) { row += q.s; x += q.wide; continue; }
            o.whole = false; for (char32_t c : q.s) { double one = measure(encodeUtf8({c})); if (!row.empty() && !isMark(c) && x + one > width) end(); row += c; x += one; }      // a word is cut in two
        }
        end(); return o;
    };
    for (double size = p.letters;; size *= 0.92) {
        double width = w * p.letters / size; Rows best = breaks(width); size_t most = size_t(std::max(1.0, std::floor(h / (size * leading(p)))));
        if (!(best.whole && best.rows.size() <= most) && size > p.letters * 0.5) continue;
        while (best.whole && best.rows.size() > 1 && best.rows.size() <= most) {       // no single word left over at the end
            width *= 0.94; Rows e = breaks(width); if (!e.whole || e.rows.size() != best.rows.size()) break;
            best = std::move(e);
        }
        Fitted f; f.size = size; for (size_t i = 0; i < std::min(most, best.rows.size()); i++) f.rows.push_back(encodeUtf8(best.rows[i]));
        return f;
    }
}

// MARK: ink

/// Runs over every row, then every column.
template <class F> static void bothWays(Mask& m, F line) {
    std::vector<uint8_t> in(size_t(std::max(m.w, m.h))), out(in.size());
    for (int y = 0; y < m.h; y++) { uint8_t* r = &m.px[size_t(y) * m.w]; std::copy_n(r, m.w, in.data()); line(in.data(), r, m.w, 1); }
    for (int x = 0; x < m.w; x++) { for (int y = 0; y < m.h; y++) in[y] = m.px[size_t(y) * m.w + x]; line(in.data(), &m.px[x], m.h, m.w); }
}
/// As wide as a fingertip.
static void thicken(Mask& m, double wide) {
    int r = (int(std::lround(wide)) | 1) / 2; if (r < 1) return;
    bothWays(m, [r](const uint8_t* in, uint8_t* out, int n, int step) { for (int i = 0; i < n; i++) { uint8_t v = 0; for (int k = std::max(0, i - r); k <= std::min(n - 1, i + r); k++) v = std::max(v, in[k]); out[size_t(i) * step] = v; } });
}
void blur(Mask& m, double wide) {
    int r = (int(std::max(3l, std::lround(wide))) | 1) / 2 + 1; std::vector<uint32_t> sum, half;       // two passes of a plain average make one of these
    bothWays(m, [&](const uint8_t* in, uint8_t* out, int n, int step) {
        // `sum` holds running totals, with the ends carried on outwards
        sum.assign(size_t(n) + 2 * r + 1, 0); for (int i = 0; i < n + 2 * r; i++) sum[i + 1] = sum[i] + in[std::clamp(i - r, 0, n - 1)];
        half.assign(size_t(n) + r + 1, 0); for (int i = 0; i < n + r; i++) half[i + 1] = half[i] + (sum[i + r] - sum[i]);
        const uint32_t area = uint32_t(r) * r; for (int i = 0; i < n; i++) out[size_t(i) * step] = uint8_t((half[i + r + 1] - half[i + 1] + area / 2) / area);
    });
}
static void soften(Mask& m, double near, double far) {
    Mask g; if (far > 0) { g = m; blur(g, far); }
    blur(m, near); if (far > 0) for (size_t i = 0; i < m.px.size(); i++) m.px[i] = uint8_t(std::min(255, m.px[i] + (g.px[i] * 56 >> 8)));
}
/// A few drops run down from the letters. The same line always drips the same way.
static void drip(Mask& m, const LyricsPage& p, double scale, const std::string& words) {
    uint64_t seed = 5381; for (char c : words) seed = seed * 33 + uint8_t(c);
    seed |= 1; auto roll = [&](double a, double z) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return a + (z - a) * double(seed % 10007) / 10007; };
    struct Drop { double x, y, length, r; }; std::vector<Drop> drops;
    for (int i = 0; i < 3000 && drops.size() < 6; i++) {
        double x = roll(20, p.w - 20), y = roll(4, p.h - 4); int px = int(x * scale), py = int((p.h - y) * scale);
        if (px < m.w && py < m.h && m.px[size_t(py) * m.w + px] > 200) { double length = roll(50, 190); drops.push_back({x, y, length, roll(2.2, 3.6)}); }
    }
    for (auto& d : drops) {
        auto across = [&](double s) { return d.x + 1.5 * std::sin((d.y - s) / 23); }; double end = d.r * 1.7;
        int x0 = std::max(0, int((d.x - 10) * scale) - 2), x1 = std::min(m.w - 1, int((d.x + 10) * scale) + 2), y0 = std::max(0, int((p.h - d.y - d.r) * scale) - 2), y1 = std::min(m.h - 1, int((p.h - d.y + d.length + end) * scale) + 2);
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            double X = (x + 0.5) / scale, s = (y + 0.5) / scale - (p.h - d.y), t = std::clamp(s, 0.0, d.length), away = std::min(std::hypot(X - across(t), s - t) - d.r, std::hypot(X - across(d.length), s - d.length) - end);
            double cover = 0.9 * std::clamp(0.5 - away * scale, 0.0, 1.0); uint8_t& v = m.px[size_t(y) * m.w + x]; v = uint8_t(v + (255 - v) * cover + 0.5);
        }
    }
}
Mask drawMask(const std::string& words, const LyricsPage& p, const Area& room, double scale, const Pen& pen) {
    auto [rows, size] = fitWords(words, p, room.w, room.h, pen.measure); if (rows.empty()) return {};
    Mask m(int(std::lround(p.w * scale)), int(std::lround(p.h * scale))); const double lead = size * leading(p), k = size / p.letters; double y = room.y + room.h / 2 + lead * double(rows.size()) / 2 - size * 0.98;
    const double lean[] = {0.022, 0.012, 0.02}, shift[] = {0, 38, 12};        // nobody writes quite straight on a window
    for (size_t n = 0; n < rows.size(); n++, y -= lead) {
        double wide = pen.measure(rows[n]) * k, x = room.x + room.w / 2 - wide / 2, a = p.finger ? lean[n % 3] : 0; if (p.finger) x += std::min(shift[n % 3], std::max(0.0, room.x + room.w - x - wide));
        const double c = std::cos(a) * k * scale, s = std::sin(a) * k * scale;       // letters lying on a desk are drawn tall, or they would look squashed
        pen.write(m, rows[n], {c, -s * p.stretch, s, c * p.stretch, x * scale, m.h - y * p.stretch * scale});
    }
    if (p.finger) { thicken(m, p.letters * 0.04 * scale); drip(m, p, scale, words); }
    soften(m, (p.finger ? 7 : 11) * scale, p.finger ? 0 : 79 * scale); return m;
}

// MARK: into the room

Image lightThrough(const SceneAssets& a, const Image& lit, const Mask& m) {
    Image o(lit.w, lit.h); const Box& r = a.raw("lyrics"); Homography inv = Homography(a.quad("lyrics")).inverse(); float q[3][3]; for (int i = 0; i < 9; i++) q[i / 3][i % 3] = float(inv.m[i / 3][i % 3] / inv.m[2][2]);
    if (m.w < 2 || m.h < 2) return o;
    for (int y = 0; y < o.h; y++) for (int x = 0; x < o.w; x++) {
        float X = r.x + x + 0.5f, Y = r.y + (o.h - 1 - y) + 0.5f, z = q[2][0] * X + q[2][1] * Y + q[2][2], u = (q[0][0] * X + q[0][1] * Y + q[0][2]) / z * m.w - 0.5f, v = (1 - (q[1][0] * X + q[1][1] * Y + q[1][2]) / z) * m.h - 0.5f;
        if (!(u >= 0 && v >= 0 && u < m.w - 1 && v < m.h - 1)) continue;
        int i = int(u), j = int(v); const uint8_t* t = &m.px[size_t(j) * m.w + i]; int f = int((u - i) * 256), g = int((v - j) * 256);
        int k = ((t[0] * (256 - f) + t[1] * f) * (256 - g) + (t[m.w] * (256 - f) + t[m.w + 1] * f) * g + 32768) >> 16; if (!k) continue;
        const uint8_t* from = lit.at(x, y); uint8_t* to = o.at(x, y); for (int c = 0; c < 4; c++) to[c] = uint8_t((from[c] * k + 127) / 255);
    }
    return o;
}
Picture lyricsPicture(const SceneAssets& a, const Image& lit, const std::string& words, const std::vector<Box>& covered, const MakePen& pen) {
    Box b = a.lyrics ? a.box("lyrics") : Box{}; if (!a.lyrics || words.empty() || lit.w != b.w || lit.h != b.h) return nullptr;
    const LyricsPage& p = *a.lyrics; std::vector<Area> things; Homography inv = Homography(a.quad("lyrics")).inverse();
    for (Box c : covered) {
        double x0 = std::max(c.x, b.x), x1 = std::min(c.x + c.w, b.x + b.w), y0 = a.height - std::min(c.y + c.h, b.y + b.h), y1 = a.height - std::max(c.y, b.y); if (x1 <= x0 || y1 <= y0) continue;
        double u0 = 1e9, u1 = -1e9, v0 = 1e9, v1 = -1e9; for (auto [x, y] : {std::pair{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}) { Point q = inv.map(x, y); u0 = std::min(u0, q.x); u1 = std::max(u1, q.x); v0 = std::min(v0, q.y); v1 = std::max(v1, q.y); }
        things.push_back({u0 * p.w, v0 * p.h / p.stretch, (u1 - u0) * p.w, (v1 - v0) * p.h / p.stretch});
    }
    Mask m = drawMask(words, p, p.room(things), std::min(1.0, b.w / p.w), pen(p, words)); return m.w ? std::make_shared<Image>(lightThrough(a, lit, m)) : nullptr;
}
}
