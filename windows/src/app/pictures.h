#pragma once
#include "win.h"
struct IStream;
namespace spindle {
/// Reads PNG and JPEG with the reader built into Windows. `most` limits the longer side. Null if it cannot be read.
Picture readPicture(const std::string& path, int most = 0);
Picture readPicture(const std::vector<uint8_t>& file, int most = 0);
bool savePicture(const Image& i, const std::string& path);
/// Letters, drawn by Windows onto a picture. Pixels; `size` is the height of the letters' em square.
enum class Weight { regular, semibold };
void drawWords(Image& on, const std::string& s, int x, int y, int w, int h, float size, Weight weight, uint32_t rgb, bool centre, bool right, bool clear);
/// Shows part of a picture on screen.
void blit(HDC dc, const Image& i, int x, int y, int w, int h);
/// Large smooth letters for the turntable's display, in scripts its dots cannot show.
void drawSmooth(Image& on, const std::string& s);
}
