#include "scene.h"
#include "songdisplay.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace spindle {
// MARK: places

Homography::Homography(const Quad& q) {
    auto [a, b, c, d] = q;
    double sx = a.x - b.x + c.x - d.x, sy = a.y - b.y + c.y - d.y, ex = b.x - c.x, ey = b.y - c.y, fx = d.x - c.x, fy = d.y - c.y, det = ex * fy - fx * ey;
    double g = (sx * fy - fx * sy) / det, h = (ex * sy - sx * ey) / det;
    double r[3][3] = {{b.x - a.x + g * b.x, d.x - a.x + h * d.x, a.x}, {b.y - a.y + g * b.y, d.y - a.y + h * d.y, a.y}, {g, h, 1}};
    std::memcpy(m, r, sizeof m);
}
Homography Homography::inverse() const {
    Homography o; double det = 0;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
        int a = (j + 1) % 3, b = (j + 2) % 3, c = (i + 1) % 3, d = (i + 2) % 3;
        o.m[i][j] = m[a][c] * m[b][d] - m[a][d] * m[b][c];
    }
    for (int k = 0; k < 3; k++) det += m[0][k] * o.m[k][0];
    for (auto& r : o.m) for (double& v : r) v /= det;
    return o;
}
Point Homography::map(double u, double v) const {
    double w = m[2][0] * u + m[2][1] * v + m[2][2];
    return {(m[0][0] * u + m[0][1] * v + m[0][2]) / w, (m[1][0] * u + m[1][1] * v + m[1][2]) / w};
}
const char* name(Slot s) { return s == Slot::now ? "now" : s == Slot::pile ? "pile" : "display"; }

// MARK: scene.json

namespace {
/// Just enough JSON for scene.json: objects, arrays and numbers.
struct Json {
    std::map<std::string, Json> object; std::vector<Json> list; double number = 0;
    const Json* get(const char* k) const { auto i = object.find(k); return i == object.end() ? nullptr : &i->second; }
};
struct Parser {
    const std::string& s; size_t i = 0; bool ok = true;
    char next() { while (i < s.size() && strchr(" \t\r\n,:", s[i])) i++; return i < s.size() ? s[i] : 0; }
    Json value(int depth = 0) {
        Json j; char c = next();
        if (!c || depth > 8) { ok = false; return j; }
        if (c == '{') { i++; while (ok && next() != '}') { std::string k = text(); if (ok) j.object[k] = value(depth + 1); } i++; }
        else if (c == '[') { i++; while (ok && next() != ']') j.list.push_back(value(depth + 1)); i++; }
        else if (c == '"') text();
        else { size_t from = i; while (i < s.size() && strchr("+-.0123456789eE", s[i])) i++; if (i == from) ok = false; else j.number = std::strtod(s.substr(from, i - from).c_str(), nullptr); }
        return j;
    }
    std::string text() {
        size_t e = next() == '"' ? s.find('"', i + 1) : std::string::npos;
        if (e == std::string::npos) { ok = false; return ""; }
        std::string t = s.substr(i + 1, e - i - 1); i = e + 1; return t;
    }
};
bool sizeFromName(const std::string& n, int& w, int& h) { char rest; return std::sscanf(n.c_str(), "%dx%d%c", &w, &h, &rest) == 2 && w > 0 && h > 0; }
}

std::shared_ptr<const SceneAssets> SceneAssets::open(const std::string& folder) {
    std::string s = readFile(folder + "/scene.json"); Parser p{s}; Json j = p.value();
    auto a = std::make_shared<SceneAssets>(); a->folder = folder;
    auto number = [&](const char* k) { auto* v = j.get(k); if (!v) p.ok = false; return v ? v->number : 0; };
    a->width = int(number("width")); a->height = int(number("height")); a->lookMin = float(number("lookMinStop")); a->lookMax = float(number("lookMaxStop"));
    for (auto [k, to] : {std::pair{"labelMeanBlack", &a->labelBlack}, {"labelMeanLight", &a->labelLight}}) {
        auto* v = j.get(k); if (!v || v->list.size() != 3) return nullptr;
        for (int i = 0; i < 3; i++) (*to)[i] = float(v->list[i].number);
    }
    if (auto* q = j.get("quads")) for (auto& [k, v] : q->object) {
        if (v.list.size() != 4) return nullptr;
        Quad o; for (int i = 0; i < 4; i++) { if (v.list[i].list.size() != 2) return nullptr; o[i] = {v.list[i].list[0].number, v.list[i].list[1].number}; }
        a->quads[k] = o;
    }
    if (auto* r = j.get("rects")) for (auto& [k, v] : r->object) {
        if (v.list.size() != 4) return nullptr;
        Box b{int(v.list[0].number), int(v.list[1].number), int(v.list[2].number), int(v.list[3].number)};
        if (b.x < 0 || b.y < 0 || b.w <= 0 || b.h <= 0 || b.x + b.w > a->width || b.y + b.h > a->height) return nullptr;
        a->rects[k] = b;
    }
    a->look = Mapped(folder + "/look.f16");
    if (!p.ok || a->width <= 0 || a->height <= 0 || !a->quads.count("label") || !a->rects.count("label") || !a->rects.count("arm") || a->look.size() != 48 * 48 * 48 * 8) return nullptr;
    return a;
}
std::shared_ptr<const SceneAssets> SceneAssets::best(const std::string& room, int w, int h) {
    std::string pick; double low = 1e9, want = double(w) / h;
    for (auto& n : listFolder(room)) {
        int a, b; if (!sizeFromName(n, a, b)) continue;
        double score = std::fabs(std::log(double(a) / b / want)) * 10 + std::fabs(std::log(double(a) / w));
        if (score < low) { low = score; pick = n; }
    }
    return pick.empty() ? nullptr : open(room + "/" + pick);
}
std::string SceneAssets::armFile(int i) { char b[16]; std::snprintf(b, sizeof b, "arm_%02d.png", i); return b; }
std::array<float, 16> SceneAssets::labelPlane() const {
    Homography h(quad("label")); double n = labelSize, H = height;
    // Picture point (x, y) from the top left is (x/n, 1 - y/n) on the label, and the scene is turned over the same way.
    double c[3][3];
    for (int r = 0; r < 3; r++) { c[r][0] = h.m[r][0] / n; c[r][1] = -h.m[r][1] / n; c[r][2] = h.m[r][2] + h.m[r][1]; }
    for (int k = 0; k < 3; k++) c[1][k] = H * c[2][k] - c[1][k];
    double w = c[2][2]; for (auto& r : c) for (double& v : r) v /= w;
    return {float(c[0][0]), float(c[1][0]), 0, float(c[2][0]), float(c[0][1]), float(c[1][1]), 0, float(c[2][1]), 0, 0, 1, 0, float(c[0][2]), float(c[1][2]), 0, float(c[2][2])};
}

// MARK: rooms

static const std::pair<const char*, const char*> known[] = {{"gold", "Golden Hour"}, {"city", "Night City"}, {"rain", "Rainy Night"}, {"dusk", "Lamplight"}};
std::string Room::title() const {
    for (auto& k : known) if (id == k.first) return k.second;
    std::string t = id; if (!t.empty() && t[0] >= 'a' && t[0] <= 'z') t[0] -= 32;
    return t;
}
std::vector<Room> Room::available(const std::string& root) {
    std::vector<Room> all;
    for (auto& n : listFolder(root)) for (auto& f : listFolder(root + "/" + n)) { int w, h; if (sizeFromName(f, w, h)) { all.push_back({n, root + "/" + n}); break; } }
    auto place = [](const Room& r) { int i = 0; for (auto& k : known) { if (r.id == k.first) return i; i++; } return 99; };
    std::stable_sort(all.begin(), all.end(), [&](auto& a, auto& b) { return place(a) < place(b); });
    return all;
}
const Room* Room::pick(const std::string& saved, const std::vector<Room>& all) {
    for (auto& r : all) if (r.id == saved) return &r;
    return all.empty() ? nullptr : &all[0];
}

// MARK: light

namespace {
typedef float V4 __attribute__((vector_size(16)));
inline V4 all4(float f) { return V4{f, f, f, f}; }

/// Half precision to single.
inline float half(uint16_t h) {
    uint32_t sign = uint32_t(h & 0x8000) << 16, bits = uint32_t(h & 0x7FFF) << 13; float f;
    const uint32_t magic = 113u << 23, top = 0x7C00u << 13;
    uint32_t e = bits & top; bits += uint32_t(127 - 15) << 23;
    if (e == top) bits += uint32_t(128 - 16) << 23;
    else if (!e) { bits += 1u << 23; float m; std::memcpy(&f, &bits, 4); std::memcpy(&m, &magic, 4); f -= m; std::memcpy(&bits, &f, 4); }
    bits |= sign; std::memcpy(&f, &bits, 4); return f;
}
inline V4 half4(const uint16_t* p) { return V4{half(p[0]), half(p[1]), half(p[2]), 1}; }

const float* toLinear() {
    static const std::vector<float> t = [] { std::vector<float> t(256); for (int i = 0; i < 256; i++) { float c = i / 255.f; t[i] = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); } return t; }();
    return t.data();
}

/// Blender's colour treatment, from the exported table.
struct Look {
    std::vector<V4> t; float lo, span;
    explicit Look(const SceneAssets& a) : t(48 * 48 * 48), lo(a.lookMin), span(a.lookMax - a.lookMin) {
        auto* p = static_cast<const uint16_t*>(a.look.data()); for (size_t i = 0; i < t.size(); i++) t[i] = half4(p + i * 4);
    }
    V4 operator()(V4 c) const {
        int w[3]; float f[3];
        for (int k = 0; k < 3; k++) {
            float p = std::clamp((std::log2(std::max(c[k], 1e-9f)) - lo) / span, 0.f, 1.f) * 47; w[k] = std::min(int(p), 46); f[k] = p - w[k];
        }
        const V4* q = &t[(size_t(w[2]) * 48 + w[1]) * 48 + w[0]];
        auto row = [&](int o) { return q[o] * all4(1 - f[0]) + q[o + 1] * all4(f[0]); };
        V4 a = row(0) * all4(1 - f[1]) + row(48) * all4(f[1]), b = row(2304) * all4(1 - f[1]) + row(2352) * all4(f[1]);
        return a * all4(1 - f[2]) + b * all4(f[2]);
    }
};

/// Art as linear light, bottom row first. Red first, like the light it is multiplied with.
struct Texture {
    int nx = 1, ny = 1; std::vector<V4> px; V4 mean{0.62f, 0.55f, 0.44f, 1};     // plain paper
    Texture(const Image* art, int side, double aspect = 1) {
        int tall = int(std::lround(side / aspect));
        if (!art || art->w < 1 || art->h < 1 || side < 1 || tall < 1) { px = {mean}; return; }
        Image i = fitted(*art, side, tall); nx = side; ny = tall; px.reserve(size_t(nx) * ny); double sum[3] = {};
        const float* lin = toLinear();
        for (int y = ny - 1; y >= 0; y--) for (int x = 0; x < nx; x++) {
            const uint8_t* b = i.at(x, y); V4 v{lin[b[2]], lin[b[1]], lin[b[0]], 1}; px.push_back(v); for (int k = 0; k < 3; k++) sum[k] += v[k];
        }
        for (int k = 0; k < 3; k++) mean[k] = float(sum[k] / (double(nx) * ny));
    }
    V4 sample(float u, float v) const {
        if (!(u >= -0.02f && u <= 1.02f && v >= -0.02f && v <= 1.02f)) return mean;   // light bounced off the cover
        float x = std::clamp(u * nx - 0.5f, 0.f, float(nx - 1)), y = std::clamp(v * ny - 0.5f, 0.f, float(ny - 1));
        int x0 = int(x), y0 = int(y), x1 = std::min(x0 + 1, nx - 1), y1 = std::min(y0 + 1, ny - 1); float f = x - x0, g = y - y0;
        const V4 *a = &px[size_t(y0) * nx], *b = &px[size_t(y1) * nx];
        return (a[x0] * all4(1 - f) + a[x1] * all4(f)) * all4(1 - g) + (b[x0] * all4(1 - f) + b[x1] * all4(f)) * all4(g);
    }
};

inline void write(V4 c, int x, int y, uint8_t* p) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u; h = (h ^ (h >> 13)) * 1274126177u;   // fine noise hides banding
    float n = float((h ^ (h >> 16)) & 1023) / 1024;
    for (int k = 0; k < 3; k++) p[2 - k] = uint8_t(std::clamp(c[k] * 255 + n, 0.f, 255.f));
    p[3] = 255;
}
double distance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }
}

Image fitted(const Image& in, int w, int h) {
    // Two passes of a smooth filter that widens when shrinking, over white in case the art is see-through.
    double k = std::max(double(w) / in.w, double(h) / in.h);
    struct Tap { int from; std::vector<float> weight; };
    auto taps = [&](int out, int size) {
        std::vector<Tap> t(out); double reach = std::max(1.0, 1 / k), off = (size - out / k) / 2;
        for (int i = 0; i < out; i++) {
            double c = (i + 0.5) / k + off - 0.5; int a = int(std::ceil(c - 2 * reach)), b = int(std::floor(c + 2 * reach)); a = std::clamp(a, 0, size - 1); b = std::clamp(b, a, size - 1);
            t[i].from = a; double sum = 0;
            for (int j = a; j <= b; j++) {
                double x = std::fabs(j - c) / reach, v = x < 1 ? (1.5 * x - 2.5) * x * x + 1 : x < 2 ? ((-0.5 * x + 2.5) * x - 4) * x + 2 : 0;
                t[i].weight.push_back(float(v)); sum += v;
            }
            for (float& v : t[i].weight) v = float(v / (sum ? sum : 1));
        }
        return t;
    };
    auto across = taps(w, in.w), down = taps(h, in.h);
    int y0 = down.front().from, y1 = down.back().from + int(down.back().weight.size());
    std::vector<V4> mid(size_t(w) * (y1 - y0));
    parallel(y1 - y0, [&](int y) {
        const uint8_t* row = in.at(0, y + y0);
        for (int x = 0; x < w; x++) {
            V4 s{}; const Tap& t = across[x];
            for (size_t j = 0; j < t.weight.size(); j++) { const uint8_t* p = row + (t.from + j) * 4; float pad = 255 - p[3]; s += V4{p[0] + pad, p[1] + pad, p[2] + pad, 255} * all4(t.weight[j]); }
            mid[size_t(y) * w + x] = s;
        }
    });
    Image out(w, h);
    parallel(h, [&](int y) {
        const Tap& t = down[y];
        for (int x = 0; x < w; x++) {
            V4 s{}; for (size_t j = 0; j < t.weight.size(); j++) s += mid[(t.from + j - y0) * w + x] * all4(t.weight[j]);
            uint8_t* p = out.at(x, y); for (int c = 0; c < 3; c++) p[c] = uint8_t(std::clamp(s[c] + 0.5f, 0.f, 255.f));
            p[3] = 255;
        }
    });
    return out;
}

Picture Compositor::patch(Slot s, const Image* art) const {
    const SceneAssets& a = *assets;
    if (!a.has(s)) return nullptr;
    const Box& r = a.raw(name(s)); const Quad& q = a.quad(name(s)); int w = r.w, h = r.h;
    Mapped base(a.file(std::string(name(s)) + "_base.f16")), light(a.file(std::string(name(s)) + "_light.f16"));
    if (base.size() != size_t(w) * h * 8 || light.size() != base.size()) return nullptr;
    Texture tex(art, std::min(1024, int(std::max(distance(q[0], q[1]), distance(q[1], q[2])) * 1.25)), s == Slot::display ? SongDisplay::aspect : 1);
    Homography inv = Homography(q).inverse(); float m[3][3]; for (int i = 0; i < 9; i++) m[i / 3][i % 3] = float(inv.m[i / 3][i % 3] / inv.m[2][2]);
    Look look(a); auto out = std::make_shared<Image>(w, h);
    auto *b = static_cast<const uint16_t*>(base.data()), *l = static_cast<const uint16_t*>(light.data());
    parallel(h, [&](int y) {
        for (int x = 0; x < w; x++) {
            V4 c{}; size_t i = (size_t(y) * w + x) * 4;
            for (auto [ox, oy] : {std::pair{0.25f, 0.25f}, {0.75f, 0.25f}, {0.25f, 0.75f}, {0.75f, 0.75f}}) {
                float X = float(r.x) + x + ox, Y = float(r.y) + y + oy, z = m[2][0] * X + m[2][1] * Y + m[2][2];
                c += tex.sample((m[0][0] * X + m[0][1] * Y + m[0][2]) / z, (m[1][0] * X + m[1][1] * Y + m[1][2]) / z);
            }
            write(look(half4(b + i) + half4(l + i) * c * all4(0.25f)), x, y, out->at(x, h - 1 - y));
        }
    });
    return out;
}

Picture Compositor::label(const Image* art) const {
    const int n = labelSize; const SceneAssets& a = *assets; Texture tex(art, n); Look look(a); auto out = std::make_shared<Image>(n, n);
    V4 mb{a.labelBlack[0], a.labelBlack[1], a.labelBlack[2], 0}, ml{a.labelLight[0], a.labelLight[1], a.labelLight[2], 0};
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
        float u = (x + 0.5f) / n, v = (y + 0.5f) / n, edge = std::clamp((0.494f - std::hypot(u - 0.5f, v - 0.5f)) * n + 0.5f, 0.f, 1.f);
        uint8_t* p = out->at(x, n - 1 - y); write(look(mb + ml * tex.sample(u, v)) * all4(edge), x, y, p); p[3] = uint8_t(edge * 255);
        for (int k = 0; k < 3; k++) p[k] = std::min(p[k], p[3]);
    }
    return out;
}
}
