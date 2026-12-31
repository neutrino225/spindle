#include "media.h"
#include "pictures.h"
#include <algorithm>
#include <atomic>
#include <objidl.h>
#include <roapi.h>
#include <winstring.h>

namespace spindle {
// These must not be in the unnamed namespace: nothing here implements them, so the compiler would take every call for impossible.
namespace winmedia {
struct Operation : IInspectable { virtual HRESULT STDMETHODCALLTYPE put_Completed(IUnknown*) = 0; virtual HRESULT STDMETHODCALLTYPE get_Completed(IUnknown**) = 0; virtual HRESULT STDMETHODCALLTYPE GetResults(void**) = 0; };
struct ManagerStatics : IInspectable { virtual HRESULT STDMETHODCALLTYPE RequestAsync(Operation**) = 0; };
struct Sessions : IInspectable { virtual HRESULT STDMETHODCALLTYPE GetAt(UINT32, void**) = 0; virtual HRESULT STDMETHODCALLTYPE get_Size(UINT32*) = 0; };
struct Manager : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetCurrentSession(void**) = 0; virtual HRESULT STDMETHODCALLTYPE GetSessions(Sessions**) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_CurrentSessionChanged(IUnknown*, INT64*) = 0; virtual HRESULT STDMETHODCALLTYPE remove_CurrentSessionChanged(INT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_SessionsChanged(IUnknown*, INT64*) = 0; virtual HRESULT STDMETHODCALLTYPE remove_SessionsChanged(INT64) = 0;
};
struct Playing : IInspectable { virtual HRESULT STDMETHODCALLTYPE get_Controls(void**) = 0; virtual HRESULT STDMETHODCALLTYPE get_PlaybackStatus(INT32*) = 0; };
struct StreamReference : IInspectable { virtual HRESULT STDMETHODCALLTYPE OpenReadAsync(Operation**) = 0; };
struct Properties : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Title(HSTRING*) = 0; virtual HRESULT STDMETHODCALLTYPE get_Subtitle(HSTRING*) = 0; virtual HRESULT STDMETHODCALLTYPE get_AlbumArtist(HSTRING*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Artist(HSTRING*) = 0; virtual HRESULT STDMETHODCALLTYPE get_AlbumTitle(HSTRING*) = 0; virtual HRESULT STDMETHODCALLTYPE get_TrackNumber(INT32*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Genres(void**) = 0; virtual HRESULT STDMETHODCALLTYPE get_AlbumTrackCount(INT32*) = 0; virtual HRESULT STDMETHODCALLTYPE get_PlaybackType(void**) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Thumbnail(StreamReference**) = 0;
};
struct Timeline : IInspectable {      // lengths and moments in ten-millionths of a second
    virtual HRESULT STDMETHODCALLTYPE get_StartTime(INT64*) = 0; virtual HRESULT STDMETHODCALLTYPE get_EndTime(INT64*) = 0; virtual HRESULT STDMETHODCALLTYPE get_MinSeekTime(INT64*) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MaxSeekTime(INT64*) = 0; virtual HRESULT STDMETHODCALLTYPE get_Position(INT64*) = 0; virtual HRESULT STDMETHODCALLTYPE get_LastUpdatedTime(INT64*) = 0;
};
struct Session : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_SourceAppUserModelId(HSTRING*) = 0; virtual HRESULT STDMETHODCALLTYPE TryGetMediaPropertiesAsync(Operation**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTimelineProperties(Timeline**) = 0; virtual HRESULT STDMETHODCALLTYPE GetPlaybackInfo(Playing**) = 0;
    virtual HRESULT STDMETHODCALLTYPE TryPlayAsync(Operation**) = 0; virtual HRESULT STDMETHODCALLTYPE TryPauseAsync(Operation**) = 0;
    // Stop, skip and the like. Spindle never touches them; they only hold their places.
    virtual void STDMETHODCALLTYPE u6() = 0; virtual void STDMETHODCALLTYPE u7() = 0; virtual void STDMETHODCALLTYPE u8() = 0;
    virtual void STDMETHODCALLTYPE u9() = 0; virtual void STDMETHODCALLTYPE u10() = 0; virtual void STDMETHODCALLTYPE u11() = 0; virtual void STDMETHODCALLTYPE u12() = 0; virtual void STDMETHODCALLTYPE u13() = 0;
    virtual void STDMETHODCALLTYPE u14() = 0; virtual void STDMETHODCALLTYPE u15() = 0; virtual void STDMETHODCALLTYPE u16() = 0; virtual void STDMETHODCALLTYPE u17() = 0; virtual void STDMETHODCALLTYPE u18() = 0;
    virtual HRESULT STDMETHODCALLTYPE add_TimelinePropertiesChanged(IUnknown*, INT64*) = 0; virtual HRESULT STDMETHODCALLTYPE remove_TimelinePropertiesChanged(INT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_PlaybackInfoChanged(IUnknown*, INT64*) = 0; virtual HRESULT STDMETHODCALLTYPE remove_PlaybackInfoChanged(INT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_MediaPropertiesChanged(IUnknown*, INT64*) = 0; virtual HRESULT STDMETHODCALLTYPE remove_MediaPropertiesChanged(INT64) = 0;
};
}
namespace {
using namespace winmedia;
// Windows.Media.Control, written out by hand because the compiler's headers do not have it yet.
// The order of the methods is the interface; the ids come from Microsoft's metadata.
constexpr IID managerStatics{0x2050c4ee, 0x11a0, 0x57de, {0xae, 0xd7, 0xc9, 0x7c, 0x70, 0x33, 0x82, 0x45}};
constexpr IID managerDone{0x10f0074e, 0x923d, 0x5510, {0x8f, 0x4a, 0xdd, 0xe3, 0x77, 0x54, 0xca, 0x0e}};
constexpr IID propertiesDone{0x84593a3d, 0x951a, 0x55b6, {0x83, 0x53, 0x52, 0x05, 0xe5, 0x77, 0x79, 0x7b}};
constexpr IID streamDone{0x3dddecf4, 0x1d39, 0x58e8, {0x83, 0xb1, 0xdb, 0xed, 0x54, 0x1c, 0x7f, 0x35}};
constexpr IID sessionsChanged{0x2e2a8630, 0xdc8c, 0x530a, {0x97, 0x46, 0xbc, 0x98, 0x4d, 0x4b, 0x02, 0x9e}};
constexpr IID mediaChanged{0x0f2ce2b7, 0xafa7, 0x5ed0, {0x8c, 0xb6, 0x8c, 0x40, 0xcf, 0x9b, 0x3a, 0x5f}};
constexpr IID playbackChanged{0x2bdf1426, 0xd41f, 0x5896, {0x89, 0x7f, 0xef, 0xc0, 0xb0, 0xfa, 0x73, 0x92}};
constexpr IID timelineChanged{0xe8bf62af, 0xfac1, 0x5fff, {0x90, 0x53, 0x0b, 0xf1, 0x91, 0xae, 0x77, 0x7e}};
constexpr IID agile{0x94ea2b94, 0xe9cc, 0x49e0, {0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90}};
constexpr IID asyncInfo{0x00000036, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};

/// Something Windows can call back, from any thread. Both kinds of callback pass the sender and one more value.
/// Windows finds Invoke by its place, right after IUnknown's three, so nothing else here may be virtual.
struct Callback final : IUnknown {
    const IID kind; std::function<void()> f; std::atomic<ULONG> n{1};
    Callback(const IID& k, std::function<void()> f) : kind(k), f(std::move(f)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i, void** o) override {
        if (!o) return E_POINTER;
        if (IsEqualIID(i, IID_IUnknown) || IsEqualIID(i, kind) || IsEqualIID(i, agile)) { *o = static_cast<IUnknown*>(this); AddRef(); return S_OK; }
        *o = nullptr; return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++n; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG k = --n; if (!k) delete this; return k; }
    virtual HRESULT STDMETHODCALLTYPE Invoke(void*, void*) { f(); return S_OK; }
};
Com<IUnknown> callback(const IID& k, std::function<void()> f) { Com<IUnknown> c; *c.put() = new Callback(k, std::move(f)); return c; }

/// Waits for an answer, on a worker thread, for a few seconds at most.
template <class T> Com<T> result(Operation* op, const IID& kind) {
    Com<T> r; if (!op) return r;
    std::shared_ptr<void> e(CreateEventW(nullptr, TRUE, FALSE, nullptr), [](void* h) { if (h) CloseHandle(h); });
    if (SUCCEEDED(op->put_Completed(callback(kind, [e] { SetEvent(e.get()); }).get())) && WaitForSingleObject(e.get(), 5000) == WAIT_OBJECT_0) op->GetResults(r.any());
    return r;
}
std::string text(HRESULT hr, HSTRING h) { UINT32 n = 0; const wchar_t* p = SUCCEEDED(hr) ? WindowsGetStringRawBuffer(h, &n) : nullptr; std::string s = p ? narrow(p, int(n)) : ""; WindowsDeleteString(h); return s; }
#define TEXT_OF(o, m) ([&] { HSTRING h = nullptr; HRESULT hr = (o)->get_##m(&h); return text(hr, h); }())

Com<Properties> properties(Session* s) { Com<Operation> op; s->TryGetMediaPropertiesAsync(op.put()); return result<Properties>(op.get(), propertiesDone); }
std::optional<Track> track(Player p, Properties* m) {
    std::string artist = TEXT_OF(m, Artist); if (artist.empty()) artist = TEXT_OF(m, AlbumArtist);
    return readTrack(p, TEXT_OF(m, Title), artist, TEXT_OF(m, AlbumTitle));
}
std::vector<uint8_t> bytes(StreamReference* t) {
    std::vector<uint8_t> out; Com<Operation> op; t->OpenReadAsync(op.put()); auto s = result<IInspectable>(op.get(), streamDone); if (!s) return out;
    using Make = HRESULT(WINAPI*)(IUnknown*, REFIID, void**);
    static auto make = reinterpret_cast<Make>(reinterpret_cast<void*>(GetProcAddress(LoadLibraryW(L"shcore.dll"), "CreateStreamOverRandomAccessStream")));
    Com<IStream> i; if (!make || FAILED(make(s.get(), IID_IStream, i.any()))) return out;
    uint8_t b[16384]; ULONG n = 0;
    while (SUCCEEDED(i->Read(b, sizeof b, &n)) && n && out.size() < (32u << 20)) out.insert(out.end(), b, b + n);
    return out;
}
}

struct Media::Inside : std::enable_shared_from_this<Media::Inside> {
    struct One {
        Com<Session> session; Player player; INT64 a = 0, b = 0, c = 0; std::atomic<bool> gone{false}; SongClock clock;
        std::optional<Track> track; bool playing = false;
        void drop() { gone = true; session->remove_MediaPropertiesChanged(a); session->remove_PlaybackInfoChanged(b); hush(); }
        void hush() { if (c) session->remove_TimelinePropertiesChanged(std::exchange(c, 0)); }
    };
    Strand strand, covers; Com<Manager> manager; std::vector<std::shared_ptr<One>> all;   // touched on the strand only
    StaleCheck stale; std::function<void(const PlayerState&)> tell; std::function<void(Player, const std::optional<PlayPoint>&)> place; int tries = 0; bool listening = false;

    void connect() {
        Com<ManagerStatics> f; HSTRING name = nullptr; static const wchar_t k[] = L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";
        WindowsCreateString(k, UINT32(lstrlenW(k)), &name); HRESULT hr = RoGetActivationFactory(name, managerStatics, f.any()); WindowsDeleteString(name);
        Com<Operation> op; if (f) hr = f->RequestAsync(op.put());
        manager = result<Manager>(op.get(), managerDone); note("media sessions: %s (%08lx)", manager ? "ready" : "not available", (unsigned long)hr);
        auto me = shared_from_this();
        if (!manager) { if (++tries < 4) post([me] { later(me->tries * 10000, [me] { me->strand.run([me] { me->connect(); }); }); }); return; }   // Windows may still be starting
        INT64 t; manager->add_SessionsChanged(callback(sessionsChanged, [me] { me->strand.run([me] { me->list(); }); }).get(), &t); list();
    }
    void list() {
        std::vector<Player> before; for (auto& o : all) { before.push_back(o->player); o->drop(); }
        all.clear(); Com<Sessions> v; UINT32 n = 0; if (SUCCEEDED(manager->GetSessions(v.put()))) v->get_Size(&n);
        for (UINT32 i = 0; i < n; i++) {
            auto o = std::make_shared<One>(); if (FAILED(v->GetAt(i, o->session.any()))) continue;
            auto p = playerFor(TEXT_OF(o->session, SourceAppUserModelId)); if (!p) continue;
            o->player = *p; auto me = shared_from_this();
            o->session->add_MediaPropertiesChanged(callback(mediaChanged, [me, o] { me->strand.run([me, o] { me->read(*o, true); }); }).get(), &o->a);
            o->session->add_PlaybackInfoChanged(callback(playbackChanged, [me, o] { me->strand.run([me, o] { me->read(*o, false); }); }).get(), &o->b);
            all.push_back(o); if (listening) listen(o);
        }
        for (auto& o : all) read(*o, true);
        for (Player p : before) if (std::none_of(all.begin(), all.end(), [&](auto& o) { return o->player == p; })) say({p, {}, false});
    }
    void read(One& o, bool song) {
        if (o.gone) return;
        std::optional<Track> t; if (song) if (auto m = properties(o.session.get())) t = track(o.player, m.get());
        Com<Playing> p; INT32 s = 0; if (SUCCEEDED(o.session->GetPlaybackInfo(p.put())) && p) p->get_PlaybackStatus(&s);
        o.playing = isPlaying(Playback(s), o.playing);
        o.clock.playing(o.playing, seconds()); report(o); if (t && t != o.track) { if (o.track) o.clock.song(seconds()); o.track = t; }
        if (!o.track) return;
        if (!o.playing) for (auto& x : all) if (x.get() != &o && x->player == o.player && x->playing) return;     // another window of the same player is the one playing
        say({o.player, o.track, o.playing});
    }
    void report(One& o) {
        Com<Timeline> l; INT64 a = 0, b = 0, p = 0, at = 0; if (o.gone || FAILED(o.session->GetTimelineProperties(l.put())) || !l) return;
        l->get_StartTime(&a); l->get_EndTime(&b); l->get_Position(&p); l->get_LastUpdatedTime(&at); FILETIME f; GetSystemTimePreciseAsFileTime(&f); INT64 now = INT64(f.dwHighDateTime) << 32 | f.dwLowDateTime;
        o.clock.heard({double(a) / 1e7, double(b) / 1e7, double(p) / 1e7, at, double(now - at) / 1e7}, seconds());
    }
    void listen(const std::shared_ptr<One>& o) {
        auto me = shared_from_this(); if (o->c) return;
        o->session->add_TimelinePropertiesChanged(callback(timelineChanged, [me, o] { me->strand.run([me, o] { if (o->gone || !o->c) return; me->report(*o); auto p = o->clock.at(seconds()); auto who = o->player; post([me, who, p] { me->place(who, p); }); }); }).get(), &o->c);
    }
    void say(PlayerState s) { auto me = shared_from_this(); post([me, s] { me->tell(s); }); }

    std::vector<uint8_t> cover(const PlayerState& s, bool& same) {
        std::vector<std::shared_ptr<One>> now; std::shared_ptr<void> e(CreateEventW(nullptr, TRUE, FALSE, nullptr), [](void* h) { CloseHandle(h); });
        auto me = shared_from_this(); auto copy = std::make_shared<std::vector<std::shared_ptr<One>>>();
        strand.run([me, copy, e] { *copy = me->all; SetEvent(e.get()); }); if (WaitForSingleObject(e.get(), 15000) != WAIT_OBJECT_0) return {};
        same = false;
        for (auto& o : *copy) if (o->player == s.player) if (auto m = properties(o->session.get())) if (track(o->player, m.get()) == s.track) {     // still the same song?
            same = true; Com<StreamReference> t; if (SUCCEEDED(m->get_Thumbnail(t.put())) && t) return bytes(t.get());
        }
        return {};
    }
};

void Media::start() {
    in = std::make_shared<Inside>(); in->tell = [this](const PlayerState& s) { if (onState) onState(s); };
    in->place = [this](Player who, const std::optional<PlayPoint>& p) { if (onPoint) onPoint(who, p); };
    in->strand.run([i = in] { i->connect(); });
}
void Media::point(Player who, std::function<void(std::optional<PlayPoint>)> done) {
    if (!in) { post([done] { done({}); }); return; }
    in->strand.run([i = in, who, done] {
        i->listening = true; std::shared_ptr<Inside::One> best; for (auto& o : i->all) { i->listen(o); if (o->player == who && (!best || (o->playing && !best->playing))) best = o; }
        std::optional<PlayPoint> p; if (best) { i->report(*best); p = best->clock.at(seconds()); } post([done, p] { done(p); });
    });
}
void Media::quiet() { if (in) in->strand.run([i = in] { i->listening = false; for (auto& o : i->all) o->hush(); }); }
void Media::play(Player who, bool on) {
    if (in) in->strand.run([i = in, who, on] {
        std::shared_ptr<Inside::One> best; for (auto& o : i->all) if (o->player == who && (!best || (o->playing && !best->playing))) best = o;
        Com<Operation> op; HRESULT hr = !best ? E_FAIL : on ? best->session->TryPlayAsync(op.put()) : best->session->TryPauseAsync(op.put()); note("needle: told the player to %s (%08lx)", on ? "play" : "pause", (unsigned long)hr);
    });
}
void Media::artwork(const PlayerState& s, std::function<void(Picture)> done) {
    if (!in) { post([done] { done(nullptr); }); return; }
    in->covers.run([i = in, s, done] {
        std::vector<uint8_t> f; bool same = true;
        for (int n = 0; n < 2; n++) { f = i->cover(s, same); if (!same || !i->stale.askAgain(s.coverKey(), f, n == 1)) break; Sleep(1500); }   // a player can name a song before its picture is ready
        Picture p = same ? readPicture(f, 720) : nullptr; if (s.player == Player::spotify) p = trimSpotify(p);
        note("cover for %s: %d bytes, %d by %d", s.track->title.c_str(), int(f.size()), p ? p->w : 0, p ? p->h : 0);
        post([done, p] { done(p); });
    });
}
}
