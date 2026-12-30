#pragma once
// The files inside the installer. tools/pack.py writes them; this reads them.
#include "basics.h"

namespace spindle {
struct PackedFile { std::string path; uint32_t size, stored, crc, kind; uint64_t at; };      // kind: 0 as it is, 1 packed, 2 packed with the two bytes of every number apart
class Pack {
public:
    /// Null if there is no whole pack there. The bytes must outlive it.
    static std::unique_ptr<Pack> open(const uint8_t* p, size_t n);
    std::vector<PackedFile> files;
    uint64_t total = 0;       // once unpacked
    const PackedFile* find(const std::string& path) const;
    /// False if the file is damaged.
    bool read(const PackedFile& f, std::vector<uint8_t>& out) const;
private:
    const uint8_t* bytes = nullptr;
};
/// Undoes LZMA (lc 3, lp 0, pb 0) into exactly `m` bytes.
bool unpack(const uint8_t* in, size_t n, uint8_t* out, size_t m);
uint32_t crc32of(const uint8_t* p, size_t n);
}
