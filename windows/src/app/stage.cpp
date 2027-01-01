#include "stage.h"
#include "pictures.h"
#include <algorithm>
#include <atomic>
#include <dxgi1_3.h>
#include <cmath>

namespace spindle {
#define OK(x) SUCCEEDED(x)

std::shared_ptr<Graphics> Graphics::make() {
    auto g = std::make_shared<Graphics>(); HRESULT hr = E_FAIL;
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    for (auto kind : {D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP}) {
        hr = D3D11CreateDevice(nullptr, kind, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS, levels, 3, D3D11_SDK_VERSION, g->device.put(), nullptr, g->context.put());
        if (OK(hr)) break;
    }
    Com<IDXGIDevice> d; if (OK(hr)) hr = g->device->QueryInterface(IID_IDXGIDevice, d.any());
    if (OK(hr)) hr = DCompositionCreateDevice(d.get(), __uuidof(IDCompositionDevice), g->dcomp.any());
    note("graphics %08lx", (unsigned long)hr); return OK(hr) ? g : nullptr;
}
bool Graphics::healthy() const { BOOL ok = FALSE; return OK(dcomp->CheckDeviceState(&ok)) && ok && OK(device->GetDeviceRemovedReason()); }
Com<IDCompositionSurface> Graphics::surface(const Image& i, bool opaque) {
    Com<IDCompositionSurface> s; if (FAILED(dcomp->CreateSurface(UINT(i.w), UINT(i.h), DXGI_FORMAT_B8G8R8A8_UNORM, opaque ? DXGI_ALPHA_MODE_IGNORE : DXGI_ALPHA_MODE_PREMULTIPLIED, s.put()))) return {};
    return draw(s.get(), i) ? s : Com<IDCompositionSurface>();
}
bool Graphics::draw(IDCompositionSurface* s, const Image& i) {
    Com<ID3D11Texture2D> t; POINT at{};
    if (FAILED(s->BeginDraw(nullptr, IID_ID3D11Texture2D, t.any(), &at))) return false;
    D3D11_BOX b{UINT(at.x), UINT(at.y), 0, UINT(at.x + i.w), UINT(at.y + i.h), 1}; context->UpdateSubresource(t.get(), 0, &b, i.px.data(), UINT(i.w) * 4, 0); t.reset();
    return OK(s->EndDraw());
}
void Graphics::rest() {
    context->ClearState(); context->Flush(); Com<IDXGIDevice3> d; if (OK(device->QueryInterface(IID_IDXGIDevice3, d.any()))) d->Trim();
    HeapCompact(GetProcessHeap(), 0); SetProcessWorkingSetSize(GetCurrentProcess(), SIZE_T(-1), SIZE_T(-1));
}

std::shared_ptr<RoomPictures> RoomPictures::read(const std::string& room, int w, int h) {
    auto p = std::make_shared<RoomPictures>(); p->assets = SceneAssets::best(room, w, h); if (!p->assets) return nullptr;
    auto& a = *p->assets; p->base = readPicture(a.file("base.png")); p->arm = readPicture(a.file(SceneAssets::armFile(0))); p->fixed = readPicture(a.file("label_fixed.png"));
    return p->base && p->arm && p->fixed && p->base->w == a.width && p->base->h == a.height ? p : nullptr;
}

Stage::~Stage() { cancel(wordsTimer); cancel(mistTimer); cancel(fadeTimer); cancel(armTimer); cancel(noteTimer); }

Stage::Visual Stage::add(IDCompositionVisual* to, IDCompositionVisual* above, float x, float y) {
    Visual v; if (FAILED(g->dcomp->CreateVisual(v.put()))) return v;
    v->SetOffsetX(x); v->SetOffsetY(y); to->AddVisual(v.get(), above ? TRUE : FALSE, above); return v;
}
bool Stage::build(const RoomPictures& p, int w, int h) {
    const SceneAssets& a = *assets; auto base = g->surface(*p.base, true), fixed = g->surface(*p.fixed, false), arm = g->surface(*p.arm, false);
    if (!base || !fixed || !arm || FAILED(g->dcomp->CreateVisual(top.put()))) return false;
    top->SetBitmapInterpolationMode(DCOMPOSITION_BITMAP_INTERPOLATION_MODE_LINEAR); top->SetContent(base.get());
    IDCompositionVisual* last = nullptr;
    for (auto [slot, which] : {std::pair{&now, spindle::Slot::now}, {&pile, spindle::Slot::pile}, {&display, spindle::Slot::display}}) if (a.has(which)) {
        Box b = a.box(name(which)); slot->box = add(top.get(), last, float(b.x), float(b.y)); if (!slot->box) return false; last = slot->box.get();
    }
    if (a.has(spindle::Slot::display)) { glow = add(top.get(), last, 0, 0); if (!glow) return false; last = glow.get(); }
    for (auto* v : {&under, &paper}) { *v = add(top.get(), last, 0, 0); if (!*v) return false; last = v->get(); }       // the sticky note, and older ones beneath it
    sheet = add(paper.get(), nullptr, 0, 0); if (!sheet) return false;
    if (a.lyrics) {       // under the arm, over everything else
        Box b = a.box("lyrics"); mist = add(top.get(), last, float(b.x), float(b.y)); words.box = add(top.get(), mist.get(), float(b.x), float(b.y)); if (!mist || !words.box) return false; last = words.box.get();
    }
    Box b = a.box("arm"); armBox = add(top.get(), last, float(b.x), float(b.y)); if (!armBox) return false;
    armBox->SetClip(D2D_RECT_F{0, 0, float(b.w), float(b.h)}); armPicture = add(armBox.get(), nullptr, 0, 0); if (!armPicture) return false; armPicture->SetContent(arm.get());
    // The label lies on the record in perspective, and turns within that.
    plane = add(top.get(), armBox.get(), 0, 0); if (!plane) return false; plane->SetBorderMode(DCOMPOSITION_BORDER_MODE_SOFT);
    Com<IDCompositionMatrixTransform3D> m; if (FAILED(g->dcomp->CreateMatrixTransform3D(m.put())) || FAILED(g->dcomp->CreateRotateTransform(turn.put()))) return false;
    auto f = a.labelPlane(); D3DMATRIX d; std::copy(f.begin(), f.end(), &d.m[0][0]); m->SetMatrix(d); plane->SetEffect(m.get());
    turner = add(plane.get(), nullptr, 0, 0); if (!turner) return false; turn->SetCenterX(labelSize / 2.f); turn->SetCenterY(labelSize / 2.f); turn->SetAngle(0.f); turner->SetTransform(turn.get()); label.box = turner;
    b = a.box("label"); Visual shine = add(top.get(), plane.get(), float(b.x), float(b.y)); if (!shine) return false; shine->SetContent(fixed.get());
    fit(w, h); return true;
}
void Stage::fit(int w, int h) {
    width = w; height = h; double k = std::max(double(w) / assets->width, double(h) / assets->height);     // fill the display
    top->SetTransform(D2D_MATRIX_3X2_F{{{float(k), 0, 0, float(k), float((w - assets->width * k) / 2), float((h - assets->height * k) / 2)}}});
}
Rect Stage::moving() const {
    Box a = assets->box("arm"), l = assets->box("label"); int x0 = std::min(a.x, l.x), y0 = std::min(a.y, l.y), x1 = std::max(a.x + a.w, l.x + l.w), y1 = std::max(a.y + a.h, l.y + l.h);
    return onDisplay(x0, y0, x1, y1);
}
Rect Stage::wordsPlace() const { Box b = assets->box("lyrics"); return onDisplay(b.x, b.y, b.x + b.w, b.y + b.h); }
Rect Stage::armPlace() const { Box b = assets->box("arm"); return onDisplay(b.x, b.y, b.x + b.w, b.y + b.h); }
Box Stage::toScene(const Rect& r) const {
    double k = std::max(double(width) / assets->width, double(height) / assets->height), ox = (width - assets->width * k) / 2, oy = (height - assets->height * k) / 2; int x = int(std::floor((r.x0 - ox) / k)), y = int(std::floor((r.y0 - oy) / k));
    return {x, y, int(std::ceil((r.x1 - ox) / k)) - x, int(std::ceil((r.y1 - oy) / k)) - y};
}
Rect Stage::onDisplay(int x0, int y0, int x1, int y1) const {
    double k = std::max(double(width) / assets->width, double(height) / assets->height), ox = (width - assets->width * k) / 2, oy = (height - assets->height * k) / 2;
    return {std::max(0, int(x0 * k + ox)), std::max(0, int(y0 * k + oy)), std::min(width, int(x1 * k + ox)), std::min(height, int(y1 * k + oy))};
}

void Stage::finishFades() {
    cancel(fadeTimer);
    for (Slot* s : {&now, &pile, &display, &label}) if (s->coming) {
        s->coming->SetEffect(nullptr); if (s->picture) s->box->RemoveVisual(s->picture.get());
        s->picture = std::move(s->coming); s->coming.reset();
    }
}
void Stage::put(Slot& s, const Picture& p, bool opaque, bool fade) {
    if (!p || !s.box) return;
    auto f = g->surface(*p, opaque); if (!f) return;
    if (!fade || !s.picture) { if (!s.picture) s.picture = add(s.box.get(), nullptr, 0, 0); if (s.picture) s.picture->SetContent(f.get()); return; }
    Com<IDCompositionAnimation> a; Com<IDCompositionEffectGroup> e; const double length = 0.6;
    if (FAILED(g->dcomp->CreateAnimation(a.put())) || FAILED(g->dcomp->CreateEffectGroup(e.put()))) { s.picture->SetContent(f.get()); return; }
    a->AddCubic(0, 0, float(1 / length), 0, 0); a->End(length, 1); e->SetOpacity(a.get());
    s.coming = add(s.box.get(), s.picture.get(), 0, 0); if (!s.coming) return; s.coming->SetEffect(e.get()); s.coming->SetContent(f.get());
}
void Stage::show(const Patches& p, bool animated) {
    if (p.bars && glow) { noBars(); art = p.bars; glow->SetOffsetX(float(art->box.x)); glow->SetOffsetY(float(art->box.y)); }
    finishFades(); put(now, p.now, true, animated); put(pile, p.pile, true, animated); put(display, p.display, true, animated); put(label, p.label, false, animated); g->dcomp->Commit();
    if (now.coming || pile.coming || display.coming || label.coming)
        fadeTimer = later(750, [w = weak_from_this()] { if (auto s = w.lock()) { s->fadeTimer = 0; s->finishFades(); s->g->dcomp->Commit(); s->g->rest(); } });
}

void Stage::bars(const std::vector<bool>& on) {
    if (!art) return;
    if (std::find(on.begin(), on.end(), true) == on.end()) { if (glows) { glows = false; glow->SetContent(nullptr); g->dcomp->Commit(); } return; }
    Image i = art->draw(on); if (!dots) dots = g->surface(i, false); else if (!g->draw(dots.get(), i)) dots.reset();
    if (!dots) return;
    if (!glows) { glows = true; glow->SetContent(dots.get()); }
    g->dcomp->Commit();
}
void Stage::noBars() { if (!art) return; glow->SetContent(nullptr); glows = false; dots.reset(); art.reset(); g->dcomp->Commit(); }

void Stage::stick(const std::shared_ptr<const NotePictures>& p, bool animated) {
    cancel(noteTimer); double t = seconds(); bool had = !noteEdge.empty(); auto me = weak_from_this();
    auto bare = [](Stage& s) { s.under->SetContent(nullptr); s.sheet->SetContent(nullptr); s.under->SetEffect(nullptr); s.paper->SetEffect(nullptr); };
    if (!p) {
        noteEdge.clear(); if (!had) return;
        if (!animated) bare(*this); else { for (auto* v : {&under, &paper}) fade(v->get(), 1, 0, 0.35, t); noteTimer = later(450, [me, bare] { if (auto s = me.lock()) { s->noteTimer = 0; bare(*s); s->g->dcomp->Commit(); s->g->rest(); } }); }
        g->dcomp->Commit(); return;
    }
    auto settled = g->surface(*p->top, false), below = p->under ? g->surface(*p->under, false) : Com<IDCompositionSurface>(), way = p->landing && animated ? g->surface(*p->landing, false) : Com<IDCompositionSurface>(); if (!settled) return;
    noteBox = p->box; noteEdge = p->edge; float x = float(p->box.x), y = float(p->box.y); const int w = p->box.w, h = p->box.h;
    for (auto* v : {&under, &paper}) { (*v)->SetEffect(nullptr); (*v)->SetOffsetX(x); (*v)->SetOffsetY(y); (*v)->SetClip(D2D_RECT_F{0, 0, float(w), float(h)}); }
    under->SetContent(below.get()); sheet->SetContent(settled.get()); sheet->SetOffsetX(0.f); sheet->SetOffsetY(0.f); double over = 0.45;
    if (way) {       // all its positions are one picture, pulled past a window of one note's size
        Com<IDCompositionAnimation> ax, ay; over = p->frames / p->fps;
        if (OK(g->dcomp->CreateAnimation(ax.put())) && OK(g->dcomp->CreateAnimation(ay.put()))) {
            ax->SetAbsoluteBeginTime(ticks(t)); ay->SetAbsoluteBeginTime(ticks(t)); auto at = [&](int k) { return std::pair{-float(k % p->across * w), -float(k / p->across * h)}; };
            for (int k = 0; k < p->frames; k++) { ax->AddCubic(k / p->fps, at(k).first, 0, 0, 0); ay->AddCubic(k / p->fps, at(k).second, 0, 0, 0); }
            ax->End(over, at(p->frames - 1).first); ay->End(over, at(p->frames - 1).second); sheet->SetContent(way.get()); sheet->SetOffsetX(ax.get()); sheet->SetOffsetY(ay.get());
        }
        note("a note lands");
    } else if (animated && !had) for (auto* v : {&under, &paper}) fade(v->get(), 0, 1, over, t);
    noteTimer = later(int(over * 1000) + 300, [me, settled] {        // only the settled note is kept
        auto s = me.lock(); if (!s) return;
        s->noteTimer = 0; s->sheet->SetContent(settled.get()); s->sheet->SetOffsetX(0.f); s->sheet->SetOffsetY(0.f); s->paper->SetEffect(nullptr); s->under->SetEffect(nullptr); s->g->dcomp->Commit(); s->g->rest();
    });
    g->dcomp->Commit();
}
std::vector<POINT> Stage::notePlace(Rect& r) const {
    std::vector<POINT> o; if (noteEdge.empty()) return o;
    double k = std::max(double(width) / assets->width, double(height) / assets->height), ox = (width - assets->width * k) / 2, oy = (height - assets->height * k) / 2;
    r = {int(std::floor(noteBox.x * k + ox)), int(std::floor(noteBox.y * k + oy)), int(std::ceil((noteBox.x + noteBox.w) * k + ox)), int(std::ceil((noteBox.y + noteBox.h) * k + oy))};
    for (auto& p : noteEdge) o.push_back({LONG(std::lround((noteBox.x + p.x) * k + ox - r.x0)), LONG(std::lround((noteBox.y + p.y) * k + oy - r.y0))});
    return o;
}

bool Stage::fade(IDCompositionVisual* v, double from, double to, double over, double t) {
    Com<IDCompositionAnimation> a; Com<IDCompositionEffectGroup> e; if (FAILED(g->dcomp->CreateEffectGroup(e.put()))) return false;
    if (over > 0 && from != to && OK(g->dcomp->CreateAnimation(a.put()))) { a->SetAbsoluteBeginTime(ticks(t)); a->AddCubic(0, float(from), float((to - from) / over), 0, 0); a->End(over, float(to)); e->SetOpacity(a.get()); } else e->SetOpacity(float(to));
    return OK(v->SetEffect(e.get()));
}
void Stage::finishWords() {
    cancel(wordsTimer); if (words.picture) words.box->RemoveVisual(words.picture.get());
    words.picture = std::move(words.coming); words.coming.reset(); if (words.picture) words.picture->SetEffect(nullptr);
}
void Stage::lyrics(const Picture& line, const Picture& fog, bool ready, bool animated) {
    if (!words.box) return;
    if (wordsTimer) finishWords();       // the last change was still under way
    double t = seconds(), here = mistFrom + (mistTo - mistFrom) * (mistOver > 0 ? std::clamp((t - mistStart) / mistOver, 0., 1.) : 1); auto me = weak_from_this();
    if (ready && fog && !misted) if (auto f = g->surface(*fog, false)) { mist->SetContent(f.get()); misted = true; }
    if (double to = ready ? 1 : 0; to != mistTo) {
        mistFrom = here; mistTo = to; mistStart = t; mistOver = animated ? 1.2 : 0; if (misted) fade(mist.get(), here, to, mistOver, t);
        cancel(mistTimer); mistTimer = later(animated ? 1300 : 50, [me] { if (auto s = me.lock()) { s->mistTimer = 0; if (!s->mistTo) { s->mist->SetContent(nullptr); s->misted = false; } s->mist->SetEffect(nullptr); s->g->dcomp->Commit(); s->g->rest(); } });
    }
    if (line) if (auto f = g->surface(*line, false)) { words.coming = add(words.box.get(), words.picture.get(), 0, 0); if (words.coming) { words.coming->SetContent(f.get()); if (animated) fade(words.coming.get(), 0, 1, 0.35, t); } }
    if (animated && words.picture) fade(words.picture.get(), 1, 0, 0.35, t);
    if (!animated) finishWords(); else if (words.coming || words.picture) wordsTimer = later(400, [me] { if (auto s = me.lock()) { s->wordsTimer = 0; s->finishWords(); s->g->dcomp->Commit(); } });
    g->dcomp->Commit();
}

void Stage::update(bool playing, bool moving, bool animated) { wantPlaying = playing; wantMoving = moving; wantAnimated = animated; step(); }
void Stage::step() {
    if (reading) return;
    if (wantPlaying != motion.playing && wantAnimated && !strip) {     // read the arm's pictures first, because it takes a moment
        reading = true; background([w = weak_from_this(), a = assets] {
            Box b = a->box("arm"); auto all = std::make_shared<Image>(b.w, b.h * (ArmMove::last + 1)); std::atomic<bool> ok{true};
            parallel(ArmMove::last + 1, [&](int i) { auto p = readPicture(a->file(SceneAssets::armFile(i))); if (!p || p->w != b.w || p->h != b.h) { ok = false; return; } std::copy(p->px.begin(), p->px.end(), all->at(0, i * b.h)); });
            post([w, all, good = ok.load()] { if (auto s = w.lock()) { s->reading = false; if (good) s->strip = s->g->surface(*all, false); if (!s->strip) s->wantAnimated = false; s->step(); } });
        });
        return;
    }
    double t = seconds();        // where everything is now, and when the new movement starts
    if (wantPlaying != motion.playing) {
        motion.moveArm(wantPlaying, motion.armPath(wantPlaying, wantAnimated, t), t); auto& path = motion.arm.path; float h = float(assets->box("arm").h);
        cancel(armTimer);
        if (strip) {
            armPicture->SetContent(strip.get()); Com<IDCompositionAnimation> a;
            if (path.size() > 1 && OK(g->dcomp->CreateAnimation(a.put()))) {
                a->SetAbsoluteBeginTime(ticks(t)); for (size_t i = 0; i < path.size(); i++) a->AddCubic(double(i) * ArmMove::step, -h * path[i], 0, 0, 0);
                a->End(motion.arm.length(), -h * path.back()); armPicture->SetOffsetY(a.get());
            } else armPicture->SetOffsetY(-h * path.back());
            armTimer = later(int(motion.arm.length() * 1000) + 300, [w = weak_from_this()] { if (auto s = w.lock()) { s->armTimer = 0; s->settle(); } });
        } else settle();
        note("arm %s in %d pictures", wantPlaying ? "down" : "up", int(path.size()));
    }
    if (motion.turnRecord(wantMoving, wantAnimated, t)) { playTurn(t); note("record %s", wantMoving ? "turning" : "stopping"); }
    HRESULT hr = g->dcomp->Commit(); if (FAILED(hr)) note("commit failed %08lx", (unsigned long)hr);
}
/// Swaps the strip for the one picture the arm rests on.
void Stage::settle() {
    background([w = weak_from_this(), a = assets, i = motion.arm.path.back()] {
        auto p = readPicture(a->file(SceneAssets::armFile(i)));
        post([w, p, i] {
            auto s = w.lock(); if (!s || !p || s->motion.arm.path.back() != i || s->armTimer) return;      // it has moved on since
            auto f = s->g->surface(*p, false); if (!f) return;
            s->armPicture->SetContent(f.get()); s->armPicture->SetOffsetY(0.f); s->strip.reset(); s->g->dcomp->Commit(); s->g->rest();
        });
    });
}
void Stage::playTurn(double t) {
    // The same curve as Spin, in degrees and turned over, because Windows counts down the screen.
    const Spin& s = motion.spin; const double k = -180 / 3.14159265358979323846, end = s.at(t + s.ramp) * k; Com<IDCompositionAnimation> a;
    if (!s.to && s.ramp <= 0) { turn->SetAngle(float(end)); return; }
    if (FAILED(g->dcomp->CreateAnimation(a.put()))) return;
    a->SetAbsoluteBeginTime(ticks(t));
    if (s.ramp > 0) a->AddCubic(0, float(s.angle * k), float(s.from * k), float((s.to - s.from) * k / (2 * s.ramp)), 0);
    if (s.to) { a->AddCubic(s.ramp, float(end), float(s.to * k), 0, 0); a->AddRepeat(s.ramp + Spin::turn, Spin::turn); }
    else a->End(s.ramp, float(end));
    turn->SetAngle(a.get());
}
}
