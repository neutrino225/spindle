#include "pictures.h"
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
void blit(HDC dc, const Image& i, int x, int y, int w, int h) {
    BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), i.w, -i.h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    HDC from = CreateCompatibleDC(dc); void* bits = nullptr; HBITMAP m = CreateDIBSection(dc, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (m && bits) { std::copy(i.px.begin(), i.px.end(), static_cast<uint8_t*>(bits)); HGDIOBJ old = SelectObject(from, m); BitBlt(dc, 0, 0, w, h, from, x, y, SRCCOPY); SelectObject(from, old); DeleteObject(m); }
    DeleteDC(from);
}
}
