#pragma once
// Things every part of Spindle uses. Nothing in core/ knows about Windows, so it can be tested on any computer.
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace spindle {

/// A picture: blue, green, red, alpha, already multiplied by alpha, top row first. This is what Windows draws fastest.
struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
    Image() = default;
    Image(int w, int h) : w(w), h(h), px(size_t(w) * h * 4) {}
    uint8_t* at(int x, int y) { return px.data() + (size_t(y) * w + x) * 4; }
    const uint8_t* at(int x, int y) const { return px.data() + (size_t(y) * w + x) * 4; }
};
using Picture = std::shared_ptr<const Image>;

/// What a website answered. Status 0 means there was no connection.
struct Reply { int status = 0; std::string body; };

/// A file read straight from disk when needed, so it takes no memory of its own.
class Mapped {
public:
    Mapped() = default;
    explicit Mapped(const std::string& path);
    ~Mapped();
    Mapped(Mapped&& o) noexcept { *this = std::move(o); }
    Mapped& operator=(Mapped&& o) noexcept { std::swap(p, o.p); std::swap(n, o.n); std::swap(borrowed, o.borrowed); return *this; }
    Mapped(const Mapped&) = delete;
    const void* data() const { return p; }
    size_t size() const { return n; }
    /// Looked in first, for files that are not on disk. The installer reads its scene this way.
    static std::function<const std::vector<uint8_t>*(const std::string& path)> elsewhere;
private:
    const void* p = nullptr;
    size_t n = 0; bool borrowed = false;
};

/// Paths are UTF-8 everywhere in core.
std::string readFile(const std::string& path);
std::vector<std::string> listFolder(const std::string& path);

/// Splits work over a few threads, then lets them go.
void parallel(int count, const std::function<void(int)>& work);

std::u32string decodeUtf8(const std::string& s);
std::string encodeUtf8(const std::u32string& s);
}
