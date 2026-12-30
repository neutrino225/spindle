// Draws a scene and says how far it is from the Mac app's picture of the same moment.
// compare SCENE COVER.png PILE.png "Title|Artist" SECONDS OUT.png [MAC.png [DIFFERENCE.png]]
#include "picture.h"
using namespace spindle;
int main(int c, char** v) {
    if (c < 7) return 2;
    auto a = SceneAssets::open(v[1]); auto art = png::read(v[2]), old = png::read(v[3]); if (!a || !art || !old) { puts("cannot read the scene or covers"); return 2; }
    std::string s = v[4]; size_t bar = s.find('|'); Compositor k(a); Image d = SongDisplay::draw(Track{s.substr(0, bar), bar == s.npos ? "" : s.substr(bar + 1), ""}, {});
    Motion m; m.moveArm(true, m.armPath(true, true, 0), 0); m.turnRecord(true, true, 0); double t = atof(v[5]);
    Image out = compose(*a, {k.patch(Slot::now, art.get()), k.label(art.get()), k.patch(Slot::pile, old.get()), k.patch(Slot::display, &d)}, m.arm.at(t), m.spin.at(t)); png::write(out, v[6]);
    if (c < 8) return 0;
    auto mac = png::read(v[7]); if (!mac || mac->w != out.w || mac->h != out.h) { puts("the Mac picture does not match in size"); return 2; }
    auto report = [&](const char* n, Box b) { double sum = 0; int worst = 0, off = 0; for (int y = b.y; y < b.y + b.h; y++) for (int x = b.x; x < b.x + b.w; x++) { int most = 0; for (int q = 0; q < 3; q++) { int e = abs(int(out.at(x, y)[q]) - mac->at(x, y)[q]); sum += e; most = std::max(most, e); } worst = std::max(worst, most); off += most > 16; }
        printf("  %-8s average %.2f of 255, largest %d, clearly different %.2f%%\n", n, sum / (3.0 * b.w * b.h), worst, 100.0 * off / (double(b.w) * b.h)); };
    report("all", {0, 0, out.w, out.h}); for (auto n : {"now", "pile", "display"}) if (a->has(std::string(n) == "now" ? Slot::now : std::string(n) == "pile" ? Slot::pile : Slot::display)) report(n, a->box(n)); report("label", a->box("label")); report("arm", a->box("arm"));
    if (c > 8) { for (size_t i = 0; i < out.px.size(); i++) out.px[i] = i % 4 == 3 ? 255 : uint8_t(std::min(255, abs(int(out.px[i]) - mac->px[i]) * 8)); png::write(out, v[8]); }
}
