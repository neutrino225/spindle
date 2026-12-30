#pragma once
#include "../src/core/motion.h"
#include "../src/core/songdisplay.h"
#include "../src/core/whole.h"
#include "png.h"
namespace spindle {
inline Image compose(const SceneAssets& a, const Shown& s, int arm, double angle) { return compose(a, s, arm, angle, [](const std::string& p) { return png::read(p); }); }
}
