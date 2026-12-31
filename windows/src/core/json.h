#pragma once
// Just enough JSON for the room files and for what lrclib.net and GitHub answer.
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace spindle {
struct Json {
    std::map<std::string, Json> object; std::vector<Json> list; std::string text; double number = 0; std::optional<bool> truth; bool isText = false, isNumber = false;
    const Json* get(const char* k) const { auto i = object.find(k); return i == object.end() ? nullptr : &i->second; }
    /// Empty if there is no such text.
    std::string word(const char* k) const { auto* v = get(k); return v ? v->text : ""; }
    /// Nothing if it is not JSON, or goes on for too deep.
    static std::optional<Json> read(const std::string& s);
};
}
