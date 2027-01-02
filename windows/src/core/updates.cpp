#include "updates.h"
#include "json.h"
#include <algorithm>
#include <array>

namespace spindle {
/// Exactly three plain numbers. Anything else is not a version of ours.
static std::optional<std::array<int, 3>> numbers(const std::string& v) {
    std::array<int, 3> n{}; size_t part = 0, digits = 0;
    for (char c : v) {
        if (c == '.') { if (!digits || ++part > 2) return {}; digits = 0; continue; }
        if (c < '0' || c > '9' || ++digits > 6) return {};
        n[part] = n[part] * 10 + (c - '0');
    }
    if (part != 2 || !digits) return {};
    return n;
}
std::optional<std::string> Updates::newer(const std::string& mine, const std::string& answer) { auto f = read(mine, answer); return f ? std::optional(f->version) : std::nullopt; }
std::optional<Updates::Found> Updates::read(const std::string& mine, const std::string& answer) {
    auto r = Json::read(answer); if (!r) return {};
    auto no = [&](const char* k) { auto* v = r->get(k); return v && v->truth == false; }; auto* files = r->get("assets"); std::string tag = r->word("tag_name");
    if (!no("draft") || !no("prerelease") || !files || tag.empty() || tag[0] != 'v') return {};
    auto file = std::find_if(files->list.begin(), files->list.end(), [](auto& f) { return f.word("name") == "Spindle-Setup.exe" && f.word("state") == "uploaded"; }); if (file == files->list.end()) return {};      // the Mac's can be there first
    auto theirs = numbers(tag.substr(1)), ours = numbers(mine); if (!theirs || !ours || *theirs <= *ours) return {};
    Found o; o.version = std::to_string((*theirs)[0]) + "." + std::to_string((*theirs)[1]) + "." + std::to_string((*theirs)[2]); if (auto* n = file->get("size"); n && n->number > 0 && n->number < 1e9) o.size = int64_t(n->number);
    std::string sum = file->word("digest"); if (sum.size() == 71 && !sum.compare(0, 7, "sha256:")) { sum.erase(0, 7); for (char& c : sum) if (c >= 'A' && c <= 'F') c += 32; if (sum.find_first_not_of("0123456789abcdef") == std::string::npos) o.sha256 = sum; }
    return o;
}
std::string Updates::page(const std::string& version) { return "https://github.com/neutrino225/spindle/releases/tag/v" + version; }

void Updates::turn(bool want) {
    if (want == on) return;
    on = want; turns++; last.reset(); world.sleep();
    if (on) world.wake(soon, [this] { look(); }); else set({});
}
void Updates::look() {
    last = world.now(); world.wake(day, [this] { look(); });
    world.ask([this, asked = turns](std::optional<std::string> answer) { if (asked == turns && answer) set(read(mine, *answer)); });      // offline: what was known still holds, and tomorrow is soon enough
}
void Updates::check(std::function<void(Answer)> done) {
    world.ask([this, done = std::move(done)](std::optional<std::string> answer) {
        auto r = answer ? Json::read(*answer) : std::nullopt; std::string tag = r ? r->word("tag_name") : ""; if (tag.empty() || tag[0] != 'v' || !numbers(tag.substr(1))) { done(Answer::none); return; }
        set(read(mine, *answer)); done(found ? Answer::newer : Answer::current);
    });
}
void Updates::resumed() { if (on && last) world.wake(std::max(soon, *last + day - world.now()), [this] { look(); }); }
}
