#include "whole.h"
#include <algorithm>
#include <cmath>

namespace spindle {
static void over(uint8_t* p, const float* c) { for (int k = 0; k < 4; k++) p[k] = uint8_t(std::clamp(c[k] + p[k] * (1 - c[3] / 255) + 0.5f, 0.f, 255.f)); }
void place(Image& out, const Image& i, Box b) { for (int y = 0; y < i.h; y++) for (int x = 0; x < i.w; x++) { const uint8_t* q = i.at(x, y); float c[4] = {float(q[0]), float(q[1]), float(q[2]), float(q[3])}; over(out.at(b.x + x, b.y + y), c); } }
Image compose(const SceneAssets& a, const Shown& s, int arm, double angle, const Reader& read) {
    auto base = read(a.file("base.png")), above = read(a.file(SceneAssets::armFile(arm))), shine = read(a.file("label_fixed.png")); if (!base || !above || !shine) return {};
    Image out = *base;
    for (auto [slot, p] : {std::pair{Slot::now, s.now}, {Slot::pile, s.pile}, {Slot::display, s.display}}) if (p) place(out, *p, a.box(name(slot)));
    place(out, *above, a.box("arm"));
    // the label: turned about its middle, then laid on the record
    auto m = a.labelPlane(); double M[3][3] = {{m[0], m[4], m[12]}, {m[1], m[5], m[13]}, {m[3], m[7], m[15]}}, I[3][3];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { int p = (j + 1) % 3, q = (j + 2) % 3, r = (i + 1) % 3, t = (i + 2) % 3; I[i][j] = M[p][r] * M[q][t] - M[p][t] * M[q][r]; }
    Box b = a.box("label"); double co = std::cos(-angle), si = std::sin(-angle), n = labelSize;
    for (int y = b.y; y < b.y + b.h; y++) for (int x = b.x; x < b.x + b.w; x++) {
        double X = x + .5, Y = y + .5, w = I[2][0] * X + I[2][1] * Y + I[2][2], u = (I[0][0] * X + I[0][1] * Y + I[0][2]) / w - n / 2, v = (I[1][0] * X + I[1][1] * Y + I[1][2]) / w - n / 2;
        double sx = co * u + si * v + n / 2 - .5, sy = -si * u + co * v + n / 2 - .5; int x0 = int(std::floor(sx)), y0 = int(std::floor(sy)); float c[4] = {};
        for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { int px = x0 + i, py = y0 + j; if (px < 0 || py < 0 || px >= n || py >= n) continue; float k = float((i ? sx - x0 : 1 - sx + x0) * (j ? sy - y0 : 1 - sy + y0)); for (int q = 0; q < 4; q++) c[q] += s.label->at(px, py)[q] * k; }
        over(out.at(x, y), c);
    }
    place(out, *shine, b); return out;
}
}
