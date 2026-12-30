#pragma once
// The whole scene as one still picture, for the installer and the tests. The app leaves this to Windows' compositor.
#include "scene.h"

namespace spindle {
struct Shown { Picture now, label, pile, display; };
using Reader = std::function<Picture(const std::string& path)>;
/// Empty if a picture is missing. `label` is needed; the others may be left out.
Image compose(const SceneAssets& a, const Shown& s, int arm, double angle, const Reader& read);
/// Lays a picture over another.
void place(Image& out, const Image& i, Box b);
}
