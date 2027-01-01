#include "pictures.h"
#include "../core/noteart.h"
#include "../core/songdisplay.h"
#include <algorithm>
#include <objbase.h>
#include <wincodec.h>

namespace spindle {
static Com<IWICImagingFactory> factory() { Com<IWICImagingFactory> f; CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, f.any()); return f; }

static Picture decode(IWICImagingFactory* f, IWICBitmapDecoder* d, int most) {
    Com<IWICBitmapFrameDecode> frame; UINT w = 0, h = 0;
    if (FAILED(d->GetFrame(0, frame.put())) || FAILED(frame->GetSize(&w, &h)) || !w || !h || w > 16384 || h > 16384) return nullptr;
    Com<IWICFormatConverter> c; if (FAILED(f->CreateFormatConverter(c.put()))) return nullptr;
    IWICBitmapSource* from = frame.get(); Com<IWICBitmapScaler> s;
    if (most && int(std::max(w, h)) > most) {
        double k = double(most) / std::max(w, h); w = std::max(1u, UINT(w * k + 0.5)); h = std::max(1u, UINT(h * k + 0.5));
        if (FAILED(f->CreateBitmapScaler(s.put())) || FAILED(s->Initialize(frame.get(), w, h, WICBitmapInterpolationModeFant))) return nullptr;
        from = s.get();
    }
    if (FAILED(c->Initialize(from, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return nullptr;
    auto o = std::make_shared<Image>(int(w), int(h));
    return SUCCEEDED(c->CopyPixels(nullptr, w * 4, UINT(o->px.size()), o->px.data())) ? o : nullptr;
}
Picture readPicture(const std::string& path, int most) {
    auto f = factory(); Com<IWICBitmapDecoder> d;
    if (!f || FAILED(f->CreateDecoderFromFilename(wide(path).c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put()))) return nullptr;
    return decode(f.get(), d.get(), most);
}
Picture readPicture(const std::vector<uint8_t>& file, int most) {
    auto f = factory(); Com<IWICStream> s; Com<IWICBitmapDecoder> d;
    if (!f || file.empty() || FAILED(f->CreateStream(s.put())) || FAILED(s->InitializeFromMemory(const_cast<BYTE*>(file.data()), DWORD(file.size()))) ||
        FAILED(f->CreateDecoderFromStream(s.get(), nullptr, WICDecodeMetadataCacheOnDemand, d.put()))) return nullptr;
    return decode(f.get(), d.get(), most);
}
bool savePicture(const Image& i, const std::string& path) {
    std::wstring to = wide(path), part = to + L".new"; bool ok = false;
    if (auto f = factory()) {
        Com<IWICStream> s; Com<IWICBitmapEncoder> e; Com<IWICBitmapFrameEncode> fr; WICPixelFormatGUID kind = GUID_WICPixelFormat32bppBGRA;
        ok = SUCCEEDED(f->CreateStream(s.put())) && SUCCEEDED(s->InitializeFromFilename(part.c_str(), GENERIC_WRITE)) && SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, e.put())) &&
             SUCCEEDED(e->Initialize(s.get(), WICBitmapEncoderNoCache)) && SUCCEEDED(e->CreateNewFrame(fr.put(), nullptr)) && SUCCEEDED(fr->Initialize(nullptr)) && SUCCEEDED(fr->SetSize(UINT(i.w), UINT(i.h))) &&
             SUCCEEDED(fr->SetPixelFormat(&kind)) && IsEqualGUID(kind, GUID_WICPixelFormat32bppBGRA) && SUCCEEDED(fr->WritePixels(UINT(i.h), UINT(i.w) * 4, UINT(i.px.size()), const_cast<BYTE*>(i.px.data()))) && SUCCEEDED(fr->Commit()) && SUCCEEDED(e->Commit());
    }
    return ok && MoveFileExW(part.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING);
}

static bool hasFont(const wchar_t* name) {
    HDC dc = GetDC(nullptr); LOGFONTW f{}; f.lfCharSet = DEFAULT_CHARSET; lstrcpynW(f.lfFaceName, name, LF_FACESIZE); bool found = false;
    EnumFontFamiliesExW(dc, &f, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) { *reinterpret_cast<bool*>(p) = true; return 0; }, LPARAM(&found), 0);
    ReleaseDC(nullptr, dc); return found;
}
static HFONT font(float size, Weight w, bool clear) {
    static const bool eleven = hasFont(L"Segoe UI Variable Text");
    bool semi = w == Weight::semibold; const wchar_t* face = eleven ? (semi ? L"Segoe UI Variable Text Semibold" : L"Segoe UI Variable Text") : semi ? L"Segoe UI Semibold" : L"Segoe UI";
    if (eleven && size >= 28) face = semi ? L"Segoe UI Variable Display Semib" : L"Segoe UI Variable Display";      // cut for large sizes
    return CreateFontW(-int(size + 0.5f), 0, 0, 0, semi ? FW_SEMIBOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, clear ? CLEARTYPE_QUALITY : ANTIALIASED_QUALITY, 0, face);
}
/// Lets GDI draw on part of a picture.
template <class F> static void withDC(Image& on, int x, int y, int w, int h, F draw) {
    int x0 = std::max(0, x), y0 = std::max(0, y), x1 = std::min(on.w, x + w), y1 = std::min(on.h, y + h); if (x1 <= x0 || y1 <= y0) return;
    BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), x1 - x0, -(y1 - y0), 1, 32, BI_RGB, 0, 0, 0, 0, 0}; void* bits = nullptr;
    HDC dc = CreateCompatibleDC(nullptr); HBITMAP m = CreateDIBSection(dc, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (m && bits) {
        auto* p = static_cast<uint8_t*>(bits); size_t row = size_t(x1 - x0) * 4; HGDIOBJ old = SelectObject(dc, m);
        for (int r = y0; r < y1; r++) std::copy_n(on.at(x0, r), row, p + (r - y0) * row);
        SetBkMode(dc, TRANSPARENT); SetViewportOrgEx(dc, -x0, -y0, nullptr); draw(dc); GdiFlush();
        for (int r = y0; r < y1; r++) { uint8_t* q = on.at(x0, r); std::copy_n(p + (r - y0) * row, row, q); for (size_t k = 3; k < row; k += 4) q[k] = 255; }
        SelectObject(dc, old); DeleteObject(m);
    }
    DeleteDC(dc);
}
void drawWords(Image& on, const std::string& s, int x, int y, int w, int h, float size, Weight weight, uint32_t rgb, bool centre, bool right, bool clear) {
    withDC(on, x, y, w, h, [&](HDC dc) {
        HFONT f = font(size, weight, clear); HGDIOBJ old = SelectObject(dc, f); std::wstring t = wide(s); RECT r{x, y, x + w, y + h};
        SetTextColor(dc, RGB(rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255));
        DrawTextW(dc, t.c_str(), int(t.size()), &r, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX | (centre ? DT_CENTER : right ? DT_RIGHT : DT_LEFT));
        SelectObject(dc, old); DeleteObject(f);
    });
}
void drawSmooth(Image& on, const std::string& s) {
    withDC(on, 0, 0, on.w, on.h, [&](HDC dc) {
        HFONT f = font(118, Weight::semibold, false); HGDIOBJ old = SelectObject(dc, f); std::wstring t = wide(s); TEXTMETRICW m; GetTextMetricsW(dc, &m);
        int top = on.h - 48 - m.tmAscent; RECT r{5 * SongDisplay::dot, top, on.w - 5 * SongDisplay::dot, top + m.tmHeight}; SetTextColor(dc, RGB(255, 255, 255));
        DrawTextW(dc, t.c_str(), int(t.size()), &r, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | DT_NOCLIP); SelectObject(dc, old); DeleteObject(f);
    });
}
Pen lyricsPen(const LyricsPage& p, const std::string& words, const wchar_t* face) {
    struct Tools { HDC dc = CreateCompatibleDC(nullptr); HFONT f = nullptr; HGDIOBJ old = nullptr; UINT align = TA_BASELINE; ~Tools() { if (old) SelectObject(dc, old); if (f) DeleteObject(f); DeleteDC(dc); } };
    auto t = std::make_shared<Tools>(); std::wstring w = wide(words);
    auto use = [&](const wchar_t* name, int weight, double size) { HFONT f = CreateFontW(-int(p.letters * size + 0.5), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, name); HGDIOBJ was = SelectObject(t->dc, f); if (!t->old) t->old = was; if (t->f) DeleteObject(t->f); t->f = f; };
    auto writes = [&] {       // whether the font has every letter; marks that only join letters do not count
        std::vector<WORD> g(w.size()); if (GetGlyphIndicesW(t->dc, w.c_str(), int(w.size()), g.data(), GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR) return false;
        for (size_t i = 0; i < w.size(); i++) if (g[i] == 0xFFFF && !(w[i] >= 0x200B && w[i] <= 0x200F) && !(w[i] >= 0xFE00 && w[i] <= 0xFE0F)) return false;
        return true;
    };
    // Named one by one: the font Windows would put in by itself is thinner, and not as wide as it says.
    struct Face { const wchar_t* name; int weight; double size; };
    static const Face hands[] = {{L"Segoe Print", FW_NORMAL, 0.92}, {L"Ink Free", FW_NORMAL, 1}}, plain[] = {{L"Segoe UI", FW_SEMIBOLD, 1}, {L"Nirmala UI", FW_SEMIBOLD, 1}, {L"Leelawadee UI", FW_BOLD, 1}, {L"Malgun Gothic", FW_BOLD, 1}, {L"Microsoft YaHei UI", FW_BOLD, 1}, {L"Yu Gothic UI", FW_BOLD, 1}, {L"Microsoft JhengHei UI", FW_BOLD, 1}, {L"Ebrima", FW_BOLD, 1}};
    static const Face japanese = {L"Yu Gothic UI", FW_BOLD, 1};
    bool found = false; auto offer = [&](const Face& f) { if (found || !hasFont(f.name)) return; use(f.name, p.finger && f.weight != FW_NORMAL ? FW_NORMAL : f.weight, f.size * (p.finger && f.weight != FW_NORMAL ? 0.9 : 1)); found = writes(); };
    if (face) use(face, p.finger ? FW_NORMAL : FW_SEMIBOLD, 1);
    else {
        if (p.finger) for (auto& f : hands) offer(f);
        if (std::any_of(w.begin(), w.end(), [](wchar_t c) { return c >= 0x3040 && c < 0x3100; })) offer(japanese);       // the same signs are drawn differently in Chinese
        if (!p.finger && p.stretch <= 1) offer({L"Segoe UI Semibold", FW_SEMIBOLD, 1});       // a wall keeps letters sharper than a desk does, so they can be lighter
        for (auto& f : plain) offer(f);
        if (!found) use(L"Segoe UI", p.finger ? FW_NORMAL : FW_SEMIBOLD, p.finger ? 0.9 : 1);
    }
    SetGraphicsMode(t->dc, GM_ADVANCED);       // measured the way it is drawn
    for (wchar_t c : w) if (c >= 0x590 && c < 0x900) { t->align |= TA_RTLREADING; break; } else if (IsCharAlphaW(c)) break;       // the first letter decides which way the line runs
    SetTextAlign(t->dc, t->align);
    return {[t](const std::string& s) { std::wstring w = wide(s); SIZE z{}; GetTextExtentPoint32W(t->dc, w.c_str(), int(w.size()), &z); return double(z.cx); },
            [t](Mask& m, const std::string& s, const std::array<double, 6>& a) {
                Image i(m.w, m.h); std::wstring w = wide(s);
                withDC(i, 0, 0, i.w, i.h, [&](HDC dc) {
                    XFORM x{float(a[0]), float(a[1]), float(a[2]), float(a[3]), float(a[4]), float(a[5])}; HGDIOBJ old = SelectObject(dc, t->f); SetTextColor(dc, RGB(255, 255, 255)); SetTextAlign(dc, t->align);
                    SetGraphicsMode(dc, GM_ADVANCED); SetWorldTransform(dc, &x); ExtTextOutW(dc, 0, 0, 0, nullptr, w.c_str(), UINT(w.size()), nullptr); SelectObject(dc, old);
                });
                for (size_t k = 0; k < m.px.size(); k++) m.px[k] = std::max(m.px[k], i.px[k * 4 + 1]);
            }};
}
Pen notePen() {
    struct Face { const wchar_t* name; int weight; double size; HFONT f = nullptr; };
    struct Tools {
        HDC dc = CreateCompatibleDC(nullptr); HGDIOBJ first = nullptr; std::vector<Face> faces;
        ~Tools() { if (first) SelectObject(dc, first); for (auto& f : faces) DeleteObject(f.f); DeleteDC(dc); }
        bool has(const std::wstring& w) const {
            for (wchar_t c : w) if (c >= 0xD800 && c < 0xE000) return false;       // emoji and rare signs come in two halves
            std::vector<WORD> g(w.size()); if (GetGlyphIndicesW(dc, w.c_str(), int(w.size()), g.data(), GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR) return false;
            for (size_t i = 0; i < w.size(); i++) if (g[i] == 0xFFFF && !(w[i] >= 0x200B && w[i] <= 0x200F) && !(w[i] >= 0xFE00 && w[i] <= 0xFE0F)) return false;
            return true;
        }
        HFONT use(const std::wstring& w) {
            bool picture = w.find(wchar_t(0xFE0F)) != std::wstring::npos; for (wchar_t c : w) picture |= c >= 0xD83C && c <= 0xD83E;
            HFONT best = nullptr; if (picture) for (auto& f : faces) if (!lstrcmpW(f.name, L"Segoe UI Emoji")) best = f.f;
            if (!best) for (auto& f : faces) { HGDIOBJ was = SelectObject(dc, f.f); if (!first) first = was; if (has(w)) { best = f.f; break; } }
            if (!best) best = faces[0].f;
            HGDIOBJ was = SelectObject(dc, best); if (!first) first = was;
            return best;
        }
    };
    auto t = std::make_shared<Tools>();
    for (Face f : {Face{L"Segoe Print", FW_BOLD, 0.84}, {L"Ink Free", FW_BOLD, 1}, {L"Segoe UI", FW_NORMAL, 0.9}, {L"Segoe UI Emoji", FW_NORMAL, 0.9}, {L"Yu Gothic UI", FW_NORMAL, 0.9}, {L"Malgun Gothic", FW_NORMAL, 0.9}, {L"Microsoft YaHei UI", FW_NORMAL, 0.9}, {L"Microsoft JhengHei UI", FW_NORMAL, 0.9}, {L"Nirmala UI", FW_NORMAL, 0.9}, {L"Leelawadee UI", FW_NORMAL, 0.9}, {L"Ebrima", FW_NORMAL, 0.9}})
        if (hasFont(f.name) || (t->faces.empty() && !lstrcmpW(f.name, L"Segoe UI"))) { f.f = CreateFontW(-int(NoteArt::em * f.size + 0.5), 0, 0, 0, f.weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, f.name); t->faces.push_back(f); }
    SetGraphicsMode(t->dc, GM_ADVANCED);
    auto align = [](const std::wstring& w) -> UINT { for (wchar_t c : w) if (c >= 0x590 && c < 0x900) return TA_BASELINE | TA_RTLREADING; return TA_BASELINE; };
    return {[t](const std::string& s) { std::wstring w = wide(s); t->use(w); SIZE z{}; GetTextExtentPoint32W(t->dc, w.c_str(), int(w.size()), &z); return double(z.cx); },
            [t, align](Mask& m, const std::string& s, const std::array<double, 6>& a) {
                std::wstring w = wide(s); HFONT f = t->use(w); SIZE z{}; GetTextExtentPoint32W(t->dc, w.c_str(), int(w.size()), &z);
                double k = NoteArt::em, x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; for (auto [u, v] : {std::pair{-k / 2, -k * 1.5}, {z.cx + k / 2, -k * 1.5}, {z.cx + k / 2, k}, {-k / 2, k}}) { double x = a[0] * u + a[2] * v + a[4], y = a[1] * u + a[3] * v + a[5]; x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
                int l = std::max(0, int(x0)), top = std::max(0, int(y0)), r = std::min(m.w, int(x1) + 1), b = std::min(m.h, int(y1) + 1); if (r <= l || b <= top) return;       // only as much as one letter needs
                Image i(r - l, b - top);
                withDC(i, 0, 0, i.w, i.h, [&](HDC dc) {
                    XFORM x{float(a[0]), float(a[1]), float(a[2]), float(a[3]), float(a[4] - l), float(a[5] - top)}; HGDIOBJ old = SelectObject(dc, f); SetTextColor(dc, RGB(255, 255, 255)); SetTextAlign(dc, align(w));
                    SetGraphicsMode(dc, GM_ADVANCED); SetWorldTransform(dc, &x); ExtTextOutW(dc, 0, 0, 0, nullptr, w.c_str(), UINT(w.size()), nullptr); SelectObject(dc, old);
                });
                for (int y = 0; y < i.h; y++) for (int x = 0; x < i.w; x++) { uint8_t& to = m.px[size_t(y + top) * m.w + x + l]; to = std::max(to, i.at(x, y)[1]); }
            }};
}
void blit(HDC dc, const Image& i, int x, int y, int w, int h) {
    BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), i.w, -i.h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    HDC from = CreateCompatibleDC(dc); void* bits = nullptr; HBITMAP m = CreateDIBSection(dc, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (m && bits) { std::copy(i.px.begin(), i.px.end(), static_cast<uint8_t*>(bits)); HGDIOBJ old = SelectObject(from, m); BitBlt(dc, 0, 0, w, h, from, x, y, SRCCOPY); SelectObject(from, old); DeleteObject(m); }
    DeleteDC(from);
}
}
