#pragma once
// Reads and writes PNG files on the computer running the tests. The app itself uses Windows' own reader.
#include "../src/core/basics.h"
#include <cstdio>
#include <cstring>
#ifdef _WIN32
#include "../src/app/pictures.h"
namespace png {
inline spindle::Picture read(const std::string& path) { return spindle::readPicture(path); }
inline void write(const spindle::Image& i, const std::string& path) { spindle::savePicture(i, path); }
}
#else
#include <zlib.h>
namespace png {
using spindle::Image;
inline uint32_t be(const uint8_t* p) { return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
inline std::shared_ptr<Image> read(const std::string& path) {
    std::string s = spindle::readFile(path); auto* d = reinterpret_cast<const uint8_t*>(s.data());
    if (s.size() < 33 || memcmp(d + 1, "PNG", 3)) return nullptr;
    int w = int(be(d + 16)), h = int(be(d + 20)), depth = d[24], type = d[25]; if (depth != 8 || d[28]) return nullptr;
    int n = type == 6 ? 4 : type == 2 ? 3 : type == 4 ? 2 : type == 0 ? 1 : 0; if (!n) return nullptr;
    std::vector<uint8_t> z; for (size_t i = 8; i + 12 <= s.size();) { uint32_t len = be(d + i); if (!memcmp(d + i + 4, "IDAT", 4)) z.insert(z.end(), d + i + 8, d + i + 8 + len); i += len + 12; }
    size_t row = size_t(w) * n; std::vector<uint8_t> raw((row + 1) * h); uLongf size = raw.size(); if (uncompress(raw.data(), &size, z.data(), z.size()) || size != raw.size()) return nullptr;
    auto o = std::make_shared<Image>(w, h); std::vector<uint8_t> zero(row);
    for (int y = 0; y < h; y++) {
        uint8_t *r = &raw[(row + 1) * y + 1], f = r[-1]; const uint8_t* up = y ? r - row - 1 : zero.data();
        for (size_t x = 0; x < row; x++) {
            int a = x >= size_t(n) ? r[x - n] : 0, b = up[x], c = x >= size_t(n) ? up[x - n] : 0, p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
            r[x] += f == 1 ? a : f == 2 ? b : f == 3 ? (a + b) / 2 : f == 4 ? (pa <= pb && pa <= pc ? a : pb <= pc ? b : c) : 0;
        }
        for (int x = 0; x < w; x++) {
            const uint8_t* q = r + size_t(x) * n; uint8_t* t = o->at(x, y); int al = n == 4 ? q[3] : n == 2 ? q[1] : 255, g = n < 3;
            for (int k = 0; k < 3; k++) t[k] = uint8_t((q[g ? 0 : 2 - k] * al + 127) / 255);
            t[3] = uint8_t(al);
        }
    }
    return o;
}
inline void write(const Image& i, const std::string& path) {
    std::vector<uint8_t> raw; for (int y = 0; y < i.h; y++) { raw.push_back(0); for (int x = 0; x < i.w; x++) { const uint8_t* p = i.at(x, y); int a = p[3] ? p[3] : 1; for (int k = 2; k >= 0; k--) raw.push_back(uint8_t(std::min(255, p[k] * 255 / a))); raw.push_back(p[3]); } }
    uLongf n = compressBound(raw.size()); std::vector<uint8_t> z(n); compress2(z.data(), &n, raw.data(), raw.size(), 6);
    FILE* f = fopen(path.c_str(), "wb"); if (!f) return; fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    auto put = [](uint8_t* p, uint32_t v) { for (int k = 0; k < 4; k++) p[k] = uint8_t(v >> (24 - 8 * k)); };
    auto chunk = [&](const char* t, const uint8_t* d, size_t len) { std::vector<uint8_t> b(len + 12); put(&b[0], uint32_t(len)); memcpy(&b[4], t, 4); if (len) memcpy(&b[8], d, len); put(&b[len + 8], uint32_t(crc32(0, &b[4], uInt(len + 4)))); fwrite(b.data(), 1, b.size(), f); };
    uint8_t head[13] = {}; put(head, i.w); put(head + 4, i.h); head[8] = 8; head[9] = 6; chunk("IHDR", head, 13); chunk("IDAT", z.data(), n); chunk("IEND", nullptr, 0); fclose(f);
}
}
#endif
