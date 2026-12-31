#include "levels.h"
#include "songdisplay.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>

namespace spindle {
static constexpr double pi = 3.14159265358979323846;

void Levels::hear(const float* sound, int count, double rate) {
    if (!(rate > 0) || count <= 0) return;
    static const auto window = [] { std::array<float, size> w; for (int i = 0; i < size; i++) w[i] = float(0.5 - 0.5 * std::cos(2 * pi * i / size)); return w; }();
    static const auto turns = [] { std::array<std::complex<float>, size / 2> t; for (int i = 0; i < size / 2; i++) t[i] = std::polar(1.f, float(-2 * pi * i / size)); return t; }();
    int step = std::max(1, int(std::lround(rate / 24000))), fresh = std::min(size, count / step); double r = rate / step; float dt = float(count / rate);
    std::copy(recent.begin() + fresh, recent.end(), recent.begin());
    for (int i = 0; i < fresh; i++) { float v = 0; for (int k = 0; k < step; k++) v += sound[count - (fresh - i) * step + k]; recent[size - fresh + i] = std::isfinite(v) ? v / step : 0; }
    // A plain Fourier transform. This small, it takes a few hundredths of a millisecond.
    std::array<std::complex<float>, size> z;
    for (int i = 0, j = 0; i < size; i++) { z[j] = recent[i] * window[i]; int bit = size >> 1; for (; j & bit; bit >>= 1) j ^= bit; j |= bit; }
    for (int half = 1; half < size; half *= 2) for (int i = 0; i < size; i += half * 2) for (int k = 0; k < half; k++) {
        auto t = turns[k * (size / 2 / half)], q = z[i + k + half], p = z[i + k]; std::complex<float> x(q.real() * t.real() - q.imag() * t.imag(), q.real() * t.imag() + q.imag() * t.real());
        z[i + k] = p + x; z[i + k + half] = p - x;
    }
    for (int b = 0; b < bands; b++) {
        auto edge = [&](int i) { return 45 * std::pow(180., double(i) / bands) * size / r; };       // 45 Hz to 8 kHz
        int lo = std::max(1, int(edge(b))), hi = std::max(lo + 1, int(std::ceil(edge(b + 1)))); float e = 0;
        for (int k = lo; k < std::min(hi, size / 2); k++) e = std::max(e, std::norm(z[k]));
        e = std::sqrt(e); loudest[b] = std::max({e, loudest[b] * std::pow(0.94f, dt), 0.5f});       // follows how loud the song is, slowly
        float v = std::pow(e / loudest[b], 0.7f); bars[b] = v > bars[b] ? bars[b] + (v - bars[b]) * 0.8f : std::max(v, bars[b] - 1.95f * dt); peaks[b] = std::max(bars[b], peaks[b] - 0.675f * dt);
    }
}
void Levels::sink(float dt) { for (int b = 0; b < bands; b++) { bars[b] = std::max(0.f, bars[b] - 1.95f * dt); peaks[b] = std::max(bars[b], peaks[b] - 1.35f * dt); } }
std::vector<bool> Levels::dots() const {
    std::vector<bool> d(width * height);
    for (int b = 0; b < bands; b++) {
        int h = int(std::lround(bars[b] * 9)), top = int(std::lround(peaks[b] * 10));
        for (int y = 0; y < h; y++) d[(11 - y) * width + b * 3] = d[(11 - y) * width + b * 3 + 1] = true;
        if (top > 0) d[(11 - top) * width + b * 3] = d[(11 - top) * width + b * 3 + 1] = true;
    }
    return d;
}

std::shared_ptr<const BarsArt> BarsArt::make(const SceneAssets& a, const Picture& whole) {
    if (!a.has(Slot::display)) return nullptr;
    Box d = a.box("display"); if (!whole || whole->w != d.w || whole->h != d.h) return nullptr;
    Homography inv = Homography(a.quad("display")).inverse(); int x0 = d.w, y0 = d.h, x1 = 0, y1 = 0; std::vector<int16_t> all(size_t(d.w) * d.h, -1);
    for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) {
        Point p = inv.map(d.x + x + 0.5, a.height - (d.y + y + 0.5)); int c = int(std::floor(p.x * SongDisplay::columns)) - SongDisplay::bars, r = int(std::floor((1 - p.y) * SongDisplay::rows));
        if (c < 0 || c >= Levels::width || r < 0 || r >= Levels::height) continue;
        all[size_t(y) * d.w + x] = int16_t(r * Levels::width + c); x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x + 1); y1 = std::max(y1, y + 1);
    }
    if (x1 <= x0) return nullptr;
    auto o = std::make_shared<BarsArt>(); int w = x1 - x0, h = y1 - y0; o->box = {d.x + x0, d.y + y0, w, h}; o->lit = Image(w, h); o->dot.resize(size_t(w) * h);
    for (int y = 0; y < h; y++) { std::copy_n(whole->at(x0, y0 + y), size_t(w) * 4, o->lit.at(0, y)); std::copy_n(&all[size_t(y0 + y) * d.w + x0], w, &o->dot[size_t(y) * w]); }
    return o;
}
Image BarsArt::draw(const std::vector<bool>& on) const {
    Image o(box.w, box.h); if (on.size() != size_t(Levels::width * Levels::height)) return o;
    for (size_t i = 0; i < dot.size(); i++) if (dot[i] >= 0 && on[size_t(dot[i])]) std::memcpy(&o.px[i * 4], &lit.px[i * 4], 4);
    return o;
}
}
