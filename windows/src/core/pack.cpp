#include "pack.h"
#include <array>
#include <cstring>

namespace spindle {
uint32_t crc32of(const uint8_t* p, size_t n) {
    static const auto t = [] { std::array<uint32_t, 256> t; for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; t[i] = c; } return t; }();
    uint32_t c = ~0u; while (n--) c = t[(c ^ *p++) & 255] ^ (c >> 8);
    return ~c;
}

namespace {
struct Bits {
    const uint8_t *p, *end; uint32_t range = ~0u, code = 0; bool ok = true;
    uint8_t next() { if (p == end) { ok = false; return 0; } return *p++; }
    void level() { if (range < 1u << 24) { range <<= 8; code = code << 8 | next(); } }
    unsigned bit(uint16_t& c) {
        uint32_t b = (range >> 11) * c; unsigned r;
        if (code < b) { range = b; c = uint16_t(c + ((2048 - c) >> 5)); r = 0; } else { range -= b; code -= b; c = uint16_t(c - (c >> 5)); r = 1; }
        level(); return r;
    }
    unsigned tree(uint16_t* c, int n) { unsigned m = 1; for (int i = 0; i < n; i++) m = m << 1 | bit(c[m]); return m - (1u << n); }
    unsigned back(uint16_t* c, int n) { unsigned m = 1, s = 0; for (int i = 0; i < n; i++) { unsigned b = bit(c[m]); m = m << 1 | b; s |= b << i; } return s; }
    unsigned direct(int n) { unsigned r = 0; while (n--) { range >>= 1; code -= range; uint32_t t = 0u - (code >> 31); code += range & t; level(); r = (r << 1) + t + 1; } return r; }
};
struct Lengths {
    uint16_t c1, c2, low[8], mid[8], high[256];
    unsigned read(Bits& b) { if (!b.bit(c1)) return b.tree(low, 3); if (!b.bit(c2)) return 8 + b.tree(mid, 3); return 16 + b.tree(high, 8); }
};
struct Model { uint16_t match[12], rep[12], rep0[12], rep1[12], rep2[12], rep0Long[12], slot[4][64], spread[115], align[16], literal[8][0x300]; Lengths len, repLen; };
}
bool unpack(const uint8_t* in, size_t n, uint8_t* out, size_t m) {
    if (n < 5 || in[0]) return false;
    auto model = std::make_unique<Model>(); auto* all = reinterpret_cast<uint16_t*>(model.get()); std::fill(all, all + sizeof(Model) / 2, uint16_t(1024));
    Model& c = *model; Bits b{in + 1, in + n}; for (int i = 0; i < 4; i++) b.code = b.code << 8 | b.next();
    size_t at = 0, r0 = 0, r1 = 0, r2 = 0, r3 = 0; int state = 0;
    while (at < m && b.ok) {
        if (!b.bit(c.match[state])) {
            uint16_t* l = c.literal[(at ? out[at - 1] : 0) >> 5]; unsigned s = 1;
            if (state >= 7) {       // after a match, the byte it would have gone on with is a good guess
                unsigned guess = out[at - r0 - 1];
                do { unsigned g = guess >> 7 & 1; guess <<= 1; unsigned x = b.bit(l[((1 + g) << 8) + s]); s = s << 1 | x; if (g != x) break; } while (s < 0x100);
            }
            while (s < 0x100) s = s << 1 | b.bit(l[s]);
            out[at++] = uint8_t(s); state = state < 4 ? 0 : state < 10 ? state - 3 : state - 6; continue;
        }
        size_t len;
        if (b.bit(c.rep[state])) {
            if (!at) return false;
            if (!b.bit(c.rep0[state])) { if (!b.bit(c.rep0Long[state])) { if (r0 >= at) return false; out[at] = out[at - r0 - 1]; at++; state = state < 7 ? 9 : 11; continue; } }
            else { size_t d; if (!b.bit(c.rep1[state])) d = r1; else { if (!b.bit(c.rep2[state])) d = r2; else { d = r3; r3 = r2; } r2 = r1; } r1 = r0; r0 = d; }
            len = c.repLen.read(b); state = state < 7 ? 8 : 11;
        } else {
            r3 = r2; r2 = r1; r1 = r0; len = c.len.read(b); state = state < 7 ? 7 : 10;
            unsigned slot = b.tree(c.slot[len < 4 ? len : 3], 6);
            if (slot < 4) r0 = slot;
            else {
                int k = int(slot >> 1) - 1; r0 = size_t(2 | (slot & 1)) << k;
                if (slot < 14) r0 += b.back(c.spread + r0 - slot, k); else { r0 += size_t(b.direct(k - 4)) << 4; r0 += b.back(c.align, 4); }
                if (r0 == 0xffffffff) return false;      // the end, too early
            }
        }
        len += 2; if (r0 >= at || len > m - at) return false;
        for (const uint8_t* from = out + at - r0 - 1; len--; at++) out[at] = *from++;
    }
    return b.ok && at == m;
}

std::unique_ptr<Pack> Pack::open(const uint8_t* p, size_t n) {
    // "SPINDLE1", how many files, how long the list is, its checksum; then the list; then the files.
    auto u32 = [&](size_t i) { uint32_t v; std::memcpy(&v, p + i, 4); return v; };
    if (!p || n < 20 || std::memcmp(p, "SPINDLE1", 8)) return nullptr;
    uint32_t count = u32(8), list = u32(12); if (list > n - 20 || crc32of(p + 20, list) != u32(16)) return nullptr;
    auto k = std::make_unique<Pack>(); k->bytes = p; size_t i = 20, end = 20 + size_t(list); uint64_t at = end;
    for (uint32_t f = 0; f < count; f++) {
        if (end - i < 20) return nullptr;
        PackedFile x{"", u32(i), u32(i + 4), u32(i + 8), u32(i + 12), at}; uint32_t len = u32(i + 16); i += 20; if (len > end - i) return nullptr;
        x.path.assign(reinterpret_cast<const char*>(p + i), len); i += len; at += x.stored; k->total += x.size;
        if (x.path.empty() || x.path[0] == '/' || x.path.find("..") != std::string::npos || x.path.find_first_of(":\\") != std::string::npos || x.kind > 2) return nullptr;      // stay inside our folder
        k->files.push_back(x);
    }
    return i == end && at <= n ? std::move(k) : nullptr;
}
const PackedFile* Pack::find(const std::string& path) const { for (auto& f : files) if (f.path == path) return &f; return nullptr; }
bool Pack::read(const PackedFile& f, std::vector<uint8_t>& out) const {
    out.assign(f.size, 0); const uint8_t* from = bytes + f.at;
    if (!f.kind) { if (f.stored != f.size) return false; std::copy(from, from + f.size, out.begin()); }
    else if (!unpack(from, f.stored, out.data(), f.size)) return false;
    else if (f.kind == 2) { std::vector<uint8_t> v(f.size); size_t h = f.size / 2; for (size_t i = 0; i < h; i++) { v[2 * i + 1] = out[i]; v[2 * i] = out[h + i]; } out.swap(v); }
    return crc32of(out.data(), out.size()) == f.crc;
}
}
