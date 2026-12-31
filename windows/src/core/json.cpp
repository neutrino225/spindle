#include "json.h"
#include "basics.h"
#include <cstdlib>
#include <cstring>

namespace spindle {
namespace {
struct Parser {
    const std::string& s; size_t i = 0; bool ok = true;
    char next() { while (i < s.size() && strchr(" \t\r\n,:", s[i])) i++; return i < s.size() ? s[i] : 0; }
    Json value(int depth = 0) {
        Json j; char c = next();
        if (!c || depth > 8) { ok = false; return j; }
        if (c == '{') { i++; while (ok && next() != '}') { std::string k = text(); if (ok) j.object[k] = value(depth + 1); } i++; }
        else if (c == '[') { i++; while (ok && next() != ']') j.list.push_back(value(depth + 1)); i++; }
        else if (c == '"') { j.text = text(); j.isText = true; }
        else if (word("null")) {}
        else if (word("true")) j.truth = true;
        else if (word("false")) j.truth = false;
        else { size_t from = i; while (i < s.size() && s[i] && strchr("+-.0123456789eE", s[i])) i++; if (i == from) ok = false; else { j.number = std::strtod(s.substr(from, i - from).c_str(), nullptr); j.isNumber = true; } }
        return j;
    }
    bool word(const char* w) { size_t n = strlen(w); if (s.compare(i, n, w)) return false; i += n; return true; }
    unsigned four() {
        unsigned v = 0;
        for (int k = 0; k < 4; k++) { char c = i < s.size() ? s[i++] : 0; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (d < 0) { ok = false; return 0; } v = v * 16 + unsigned(d); }
        return v;
    }
    std::string text() {
        std::string t; if (next() != '"') { ok = false; return t; }
        i++;
        while (i < s.size() && s[i] != '"') {
            if (s[i] != '\\') { t += s[i++]; continue; }
            char c = ++i < s.size() ? s[i++] : 0;
            if (c == 'u') {
                char32_t u = four();
                if (u >= 0xD800 && u < 0xDC00 && !s.compare(i, 2, "\\u")) { i += 2; char32_t v = four(); u = v >= 0xDC00 && v < 0xE000 ? 0x10000 + ((u - 0xD800) << 10) + (v - 0xDC00) : 0xFFFD; }
                if (u >= 0xD800 && u < 0xE000) u = 0xFFFD;
                t += encodeUtf8({u});
            } else if (const char* p = c ? strchr("n\nt\tr\rb\bf\f\"\"\\\\//", c) : nullptr) t += p[1]; else ok = false;
            if (!ok) return t;
        }
        if (i >= s.size()) ok = false;
        i++; return t;
    }
};
}
std::optional<Json> Json::read(const std::string& s) { Parser p{s}; Json j = p.value(); if (!p.ok || p.next()) return {}; return j; }
}
