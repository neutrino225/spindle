#pragma once
#include "win.h"
#include "../core/lyricsart.h"
struct IStream;
namespace spindle {
/// Reads PNG and JPEG with the reader built into Windows. `most` limits the longer side. Null if it cannot be read.
Picture readPicture(const std::string& path, int most = 0);
Picture readPicture(const std::vector<uint8_t>& file, int most = 0);
bool savePicture(const Image& i, const std::string& path);
/// Letters, drawn by Windows onto a picture. Pixels; `size` is the height of the letters' em square.
enum class Weight { regular, semibold };
void drawWords(Image& on, const std::string& s, int x, int y, int w, int h, float size, Weight weight, uint32_t rgb, bool centre, bool right, bool clear);
/// Writes a line of a song: by hand on a misted window, or in plain clear letters where it is made of light. `face` picks another font, for trying them out.
Pen lyricsPen(const LyricsPage& p, const std::string& words, const wchar_t* face = nullptr);
/// Writes a note by hand, each letter in the first font that has it.
Pen notePen();
/// Shows part of a picture on screen.
void blit(HDC dc, const Image& i, int x, int y, int w, int h);
/// Large smooth letters for the turntable's display, in scripts its dots cannot show.
void drawSmooth(Image& on, const std::string& s);
}
