#include "songdisplay.h"
#include <algorithm>
#include <map>

namespace spindle {
namespace {
/// Spindle's own dot letters: five dots wide, seven high, one number per row from the top.
struct Glyph { uint8_t row[7]; };
struct Entry { char32_t c; Glyph g; };
const Entry drawn[] = {
    {U' ', {}}, {U'A', {14,17,17,31,17,17,17}}, {U'B', {30,17,17,30,17,17,30}}, {U'C', {14,17,16,16,16,17,14}}, {U'D', {30,17,17,17,17,17,30}}, {U'E', {31,16,16,30,16,16,31}},
    {U'F', {31,16,16,30,16,16,16}}, {U'G', {14,17,16,23,17,17,15}}, {U'H', {17,17,17,31,17,17,17}}, {U'I', {14,4,4,4,4,4,14}}, {U'J', {7,2,2,2,2,18,12}}, {U'K', {17,18,20,24,20,18,17}},
    {U'L', {16,16,16,16,16,16,31}}, {U'M', {17,27,21,21,17,17,17}}, {U'N', {17,25,25,21,19,19,17}}, {U'O', {14,17,17,17,17,17,14}}, {U'P', {30,17,17,30,16,16,16}}, {U'Q', {14,17,17,17,21,18,13}},
    {U'R', {30,17,17,30,20,18,17}}, {U'S', {15,16,16,14,1,1,30}}, {U'T', {31,4,4,4,4,4,4}}, {U'U', {17,17,17,17,17,17,14}}, {U'V', {17,17,17,17,17,10,4}}, {U'W', {17,17,17,21,21,21,10}},
    {U'X', {17,17,10,4,10,17,17}}, {U'Y', {17,17,17,10,4,4,4}}, {U'Z', {31,1,2,4,8,16,31}},
    {U'0', {14,17,19,21,25,17,14}}, {U'1', {4,12,4,4,4,4,14}}, {U'2', {14,17,1,2,4,8,31}}, {U'3', {31,2,4,2,1,17,14}}, {U'4', {2,6,10,18,31,2,2}}, {U'5', {31,16,30,1,1,17,14}},
    {U'6', {6,8,16,30,17,17,14}}, {U'7', {31,1,2,4,8,8,8}}, {U'8', {14,17,17,14,17,17,14}}, {U'9', {14,17,17,15,1,2,12}},
    {U'!', {4,4,4,4,4,0,4}}, {U'"', {10,10,10}}, {U'#', {10,10,31,10,31,10,10}}, {U'$', {4,15,20,14,5,30,4}}, {U'%', {24,25,2,4,8,19,3}}, {U'&', {12,18,20,8,21,18,13}}, {U'\'', {12,4,8}},
    {U'(', {2,4,8,8,8,4,2}}, {U')', {8,4,2,2,2,4,8}}, {U'*', {0,4,21,14,21,4}}, {U'+', {0,4,4,31,4,4}}, {U',', {0,0,0,0,12,4,8}}, {U'-', {0,0,0,31}}, {U'.', {0,0,0,0,0,12,12}}, {U'/', {0,1,2,4,8,16}},
    {U':', {0,12,12,0,12,12}}, {U';', {0,12,12,0,12,4,8}}, {U'<', {2,4,8,16,8,4,2}}, {U'=', {0,0,31,0,31}}, {U'>', {8,4,2,1,2,4,8}}, {U'?', {14,17,1,2,4,0,4}}, {U'@', {14,17,1,13,21,21,14}},
    {U'[', {14,8,8,8,8,8,14}}, {U'\\', {0,16,8,4,2,1}}, {U']', {14,2,2,2,2,2,14}}, {U'^', {4,10,17}}, {U'_', {0,0,0,0,0,0,31}}, {U'`', {8,4,2}}, {U'{', {2,4,4,8,4,4,2}}, {U'|', {4,4,4,4,4,4,4}}, {U'}', {8,4,4,2,4,4,8}}, {U'~', {0,0,8,21,2}},
    {U'…', {0,0,0,0,0,0,21}}, {U'·', {0,0,0,4}}, {U'•', {0,0,14,14,14}}, {U'°', {12,18,18,12}}, {U'¿', {4,0,4,8,16,17,14}}, {U'¡', {4,0,4,4,4,4,4}}, {U'×', {0,17,10,4,10,17}}, {U'♥', {0,10,31,31,14,4}}, {U'★', {4,4,31,14,14,27,17}},
    {U'€', {7,8,30,8,30,8,7}}, {U'£', {6,9,8,30,8,8,31}}, {U'¥', {17,10,31,4,31,4,4}},
    {U'Æ', {15,20,20,31,20,20,23}}, {U'Œ', {15,20,20,23,20,20,15}}, {U'Ø', {13,18,21,21,21,9,22}}, {U'Ð', {14,9,9,29,9,9,14}}, {U'Þ', {16,30,17,17,30,16,16}}, {U'Ł', {8,8,10,12,24,8,15}}, {U'Ħ', {10,31,10,14,10,10,10}},
    {U'Γ', {31,16,16,16,16,16,16}}, {U'Δ', {4,10,10,17,17,17,31}}, {U'Θ', {14,17,17,31,17,17,14}}, {U'Λ', {4,10,10,17,17,17,17}}, {U'Ξ', {31,0,0,14,0,0,31}}, {U'Π', {31,17,17,17,17,17,17}}, {U'Σ', {31,16,8,4,8,16,31}},
    {U'Φ', {4,14,21,21,21,14,4}}, {U'Ψ', {21,21,21,14,4,4,4}}, {U'Ω', {14,17,17,17,10,10,27}},
    {U'Б', {31,16,16,30,17,17,30}}, {U'Д', {6,10,10,10,10,31,17}}, {U'Ж', {21,21,14,4,14,21,21}}, {U'З', {14,17,1,6,1,17,14}}, {U'И', {17,17,19,21,25,17,17}}, {U'Л', {7,9,9,9,9,9,17}}, {U'У', {17,17,17,15,1,17,14}},
    {U'Ц', {18,18,18,18,18,31,1}}, {U'Ч', {17,17,17,15,1,1,1}}, {U'Ш', {21,21,21,21,21,21,31}}, {U'Щ', {21,21,21,21,21,31,1}}, {U'Ъ', {24,8,8,14,9,9,14}}, {U'Ы', {17,17,17,25,21,21,25}}, {U'Ь', {16,16,16,30,17,17,30}},
    {U'Э', {14,17,1,7,1,17,14}}, {U'Ю', {18,21,21,29,21,21,18}}, {U'Я', {15,17,17,15,5,9,17}}, {U'Є', {14,17,16,28,16,17,14}}, {U'Ґ', {1,31,16,16,16,16,16}},
};
/// Letters that look like one already drawn: pairs of letter and stand-in.
const char32_t same[] = U"ΑAΒBΕEΖZΗHΙIΚKΜMΝNΟOΡPΤTΥYΧXАAВBГΓЕEКKМMНHОOПΠРPСCТTФΦХXІIЈJЅSĐÐ–-—-−-‐-‑-’'‘'“\"”\"„\"«<»>♯#\u00A0 ";
/// Letters with a mark: letter, plain letter, mark.
const char32_t marked[] =
    U"À`A" U"È`E" U"Ì`I" U"Ò`O" U"Ù`U" U"Ǹ`N" U"Ѐ`Е" U"Ѝ`И" U"Á´A" U"É´E" U"Í´I" U"Ó´O" U"Ú´U" U"Ý´Y" U"Ć´C" U"Ń´N" U"Ś´S" U"Ź´Z" U"Ĺ´L" U"Ŕ´R" U"Ά´A" U"Έ´E" U"Ή´H" U"Ί´I" U"Ό´O" U"Ύ´Y" U"Ώ´Ω" U"Ѓ´Г" U"Ќ´К"
    U"Â^A" U"Ê^E" U"Î^I" U"Ô^O" U"Û^U" U"Ĉ^C" U"Ĝ^G" U"Ĥ^H" U"Ĵ^J" U"Ŝ^S" U"Ŵ^W" U"Ŷ^Y" U"Ã~A" U"Ñ~N" U"Õ~O" U"Ĩ~I" U"Ũ~U" U"Ä¨A" U"Ë¨E" U"Ï¨I" U"Ö¨O" U"Ü¨U" U"Ÿ¨Y" U"Ϊ¨I" U"Ϋ¨Y" U"Ё¨Е" U"Ї¨I" U"ÅoA" U"ŮoU"
    U"ČvC" U"ĎvD" U"ĚvE" U"ŇvN" U"ŘvR" U"ŠvS" U"ŤvT" U"ŽvZ" U"ǍvA" U"ǏvI" U"ǑvO" U"ǓvU" U"ĂuA" U"ĔuE" U"ĞuG" U"ĬuI" U"ŎuO" U"ŬuU" U"ЙuИ" U"ЎuУ" U"Ā-A" U"Ē-E" U"Ī-I" U"Ō-O" U"Ū-U" U"Ċ.C" U"Ė.E" U"Ġ.G" U"İ.I" U"Ż.Z" U"Ő=O" U"Ű=U"
    U"Ç,C" U"Ģ,G" U"Ķ,K" U"Ļ,L" U"Ņ,N" U"Ŗ,R" U"Ş,S" U"Ţ,T" U"Ș,S" U"Ț,T" U"Ą;A" U"Ę;E" U"Į;I" U"Ų;U";
struct Mark { char32_t c, combining; uint8_t high, low; bool below; };
const Mark marks[] = {{U'`', 0x300, 8, 4, false}, {U'´', 0x301, 2, 4, false}, {U'^', 0x302, 4, 10, false}, {U'~', 0x303, 13, 22, false}, {U'-', 0x304, 0, 14, false}, {U'u', 0x306, 17, 14, false}, {U'.', 0x307, 0, 4, false},
    {U'¨', 0x308, 0, 10, false}, {U'o', 0x30A, 14, 10, false}, {U'=', 0x30B, 5, 10, false}, {U'v', 0x30C, 10, 4, false}, {U',', 0x327, 4, 12, true}, {U',', 0x326, 4, 12, true}, {U';', 0x328, 2, 3, true}};

const Glyph* find(char32_t c) {
    for (const char32_t* p = same; *p; p += 2) if (*p == c) { c = p[1]; break; }
    for (auto& e : drawn) if (e.c == c) return &e.g;
    return nullptr;
}
/// Marks that sit on the letter before them, and joiners.
bool rides(char32_t c) { return (c >= 0x300 && c <= 0x36F) || (c >= 0x20D0 && c <= 0x20FF) || (c >= 0xFE00 && c <= 0xFE0F) || c == 0x200D || (c >= 0x1F3FB && c <= 0x1F3FF); }
/// Splits into what a reader would call letters.
std::vector<std::u32string> split(const std::u32string& s) {
    std::vector<std::u32string> out;
    for (char32_t c : s) { if (!out.empty() && (rides(c) || out.back().back() == 0x200D)) out.back() += c; else out.push_back({c}); }
    return out;
}
/// Thirteen rows of dots from the top. False if some part of the letter has no dots.
bool dots(const std::u32string& letter, uint8_t (&row)[SongDisplay::rows]) {
    char32_t base = letter[0]; std::vector<char32_t> on;
    for (const char32_t* p = marked; *p; p += 3) if (*p == base) { on.push_back(p[1]); base = p[2]; break; }
    const Glyph* g = find(base); if (!g) return false;
    for (int i = 0; i < 7; i++) row[3 + i] = g->row[i];
    for (size_t i = 1; i < letter.size(); i++) { bool ok = false; for (auto& m : marks) if (m.combining == letter[i]) { on.push_back(m.c); ok = true; break; } if (!ok) return false; }
    for (char32_t c : on) for (auto& m : marks) if (m.c == c) { int at = m.below ? 10 : 0; row[at] |= m.high; row[at + 1] |= m.low; break; }
    return true;
}
bool blank(char32_t c) { return c <= 32 || c == 0x85 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000; }
std::vector<std::u32string> tidy(const std::string& s) {
    std::u32string o; bool gap = false;
    for (char32_t c : upper(decodeUtf8(s))) { if (blank(c)) { gap = !o.empty(); continue; } if (gap) o += U' '; gap = false; o += c; }
    return split(o);
}
std::string join(const std::vector<std::u32string>& v) { std::u32string o; for (auto& s : v) o += s; return encodeUtf8(o); }
std::vector<std::u32string> cut(std::vector<std::u32string> s, int n) {
    if (int(s.size()) <= n) return s;
    s.resize(n - 1); while (!s.empty() && s.back() == U" ") s.pop_back();
    s.push_back(U"…"); return s;
}
}

std::u32string upper(const std::u32string& s) {
    std::u32string o;
    for (char32_t c : s) {
        if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7) || (c >= 0x3B1 && c <= 0x3CB && c != 0x3C2) || (c >= 0x430 && c <= 0x44F) || (c >= 0xFF41 && c <= 0xFF5A)) c -= 32;
        else if (c == 0xDF) { o += U"SS"; continue; }
        else if (c == 0xFF) c = 0x178;
        else if (c == 0x131) c = 'I';
        else if (c == 0x3C2) c = 0x3A3;
        else if (c == 0x3AC) c = 0x386;
        else if (c >= 0x3AD && c <= 0x3AF) c -= 37;
        else if (c == 0x3CC) c = 0x38C;
        else if (c == 0x3CD || c == 0x3CE) c -= 63;
        else if (c >= 0x450 && c <= 0x45F) c -= 80;
        else if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E) || (c >= 0x1CD && c <= 0x1DC)) c -= (c % 2 == 0);
        else if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177) || (c >= 0x1F8 && c <= 0x21F) || (c >= 0x460 && c <= 0x481) || (c >= 0x48A && c <= 0x4BF) || (c >= 0x4D0 && c <= 0x4FF) || (c >= 0x1E00 && c <= 0x1E95) || (c >= 0x1EA0 && c <= 0x1EFF)) c &= ~char32_t(1);
        o += c;
    }
    return o;
}

std::string SongDisplay::words(const std::optional<Track>& t, bool on) {
    if (!t) return "";
    const int most = on ? lettersBesideBars : letters;
    auto title = cut(tidy(t->title), most), artist = tidy(t->artist); int room = most - int(title.size()) - 3;
    return artist.empty() || title.empty() || room < std::min(5, int(artist.size())) ? join(title) : join(title) + " - " + join(cut(artist, room));
}

Image SongDisplay::draw(const std::optional<Track>& t, const Smooth& smooth, bool on) {
    std::string s = words(t, on); auto letter = split(decodeUtf8(s)); bool lit[rows][columns] = {}, all = true;
    int x = std::max(1, std::min(5, (columns - int(letter.size()) * 6) / 2));
    for (auto& l : letter) {
        uint8_t r[rows] = {}; if (!dots(l, r)) { all = false; break; }
        for (int y = 0; y < rows; y++) for (int k = 0; k < 5; k++) if (r[y] >> (4 - k) & 1 && x + k < columns) lit[y][x + k] = true;
        x += 6;
    }
    Image out(columns * dot, rows * dot);
    for (size_t i = 3; i < out.px.size(); i += 4) out.px[i] = 255;
    for (int y = 0; y < rows; y++) for (int c = 0; c < columns; c++)      // unlit dots still show faintly, as on a real one
        for (int j = 1; j < dot - 1; j++) { uint8_t* p = out.at(c * dot + 1, y * dot + j); for (int i = 0; i < dot - 2; i++, p += 4) p[0] = p[1] = p[2] = all && lit[y][c] ? 255 : 60; }
    if (!all && smooth) {
        if (!on) { smooth(out, s); return out; }
        auto copy = [](const Image& a, Image& b) { for (int y = 0; y < a.h; y++) std::copy_n(a.at(0, y), size_t(std::min(a.w, b.w)) * 4, b.at(0, y)); };
        Image left(bars * dot, rows * dot); copy(out, left); smooth(left, s); copy(left, out);
    }
    return out;
}
Image SongDisplay::allLit() {
    Image out(columns * dot, rows * dot); for (size_t i = 3; i < out.px.size(); i += 4) out.px[i] = 255;
    for (int y = 0; y < rows; y++) for (int c = bars; c < columns; c++) for (int j = 1; j < dot - 1; j++) std::fill_n(out.at(c * dot + 1, y * dot + j), (dot - 2) * 4, uint8_t(255));
    return out;
}
}
