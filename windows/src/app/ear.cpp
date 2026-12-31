#include "ear.h"
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <propidl.h>
#include <algorithm>

namespace spindle {
// Missing from the compiler's headers: how to ask for the sound of one program.
struct LoopbackOf { int type; DWORD process; int mode; };       // 1: one program; 0: with everything it started
static const wchar_t* oneProgram = L"VAD\\Process_Loopback";
static const GUID agile{0x94ea2b94, 0xe9cc, 0x49e0, {0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90}};

/// Waits for Windows to hand over the sound.
struct Answer : IActivateAudioInterfaceCompletionHandler {
    std::atomic<ULONG> refs{1}; HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr); virtual ~Answer() { CloseHandle(done); }
    STDMETHODIMP QueryInterface(REFIID id, void** o) override { if (!o) return E_POINTER; if (IsEqualIID(id, IID_IUnknown) || IsEqualIID(id, agile) || IsEqualIID(id, __uuidof(IActivateAudioInterfaceCompletionHandler))) { *o = static_cast<IActivateAudioInterfaceCompletionHandler*>(this); AddRef(); return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() override { return ++refs; }
    STDMETHODIMP_(ULONG) Release() override { ULONG n = --refs; if (!n) delete this; return n; }
    STDMETHODIMP ActivateCompleted(IActivateAudioInterfaceAsyncOperation*) override { SetEvent(done); return S_OK; }
};

/// The music app's process that is making sound, on whichever speakers it uses.
static DWORD findProcess(IMMDeviceEnumerator* all, Player who) {
    Com<IMMDeviceCollection> list; UINT n = 0; DWORD quiet = 0; if (FAILED(all->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, list.put())) || FAILED(list->GetCount(&n))) return 0;
    for (UINT i = 0; i < n; i++) {
        Com<IMMDevice> d; Com<IAudioSessionManager2> m; Com<IAudioSessionEnumerator> e; int k = 0;
        if (FAILED(list->Item(i, d.put())) || FAILED(d->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, m.any())) || FAILED(m->GetSessionEnumerator(e.put())) || FAILED(e->GetCount(&k))) continue;
        for (int j = 0; j < k; j++) {
            Com<IAudioSessionControl> c; Com<IAudioSessionControl2> c2; DWORD pid = 0; AudioSessionState s = AudioSessionStateInactive;
            if (FAILED(e->GetSession(j, c.put())) || FAILED(c->QueryInterface(__uuidof(IAudioSessionControl2), c2.any())) || FAILED(c2->GetProcessId(&pid)) || !pid) continue;
            HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) continue;
            wchar_t path[1024]; DWORD size = 1024; bool named = QueryFullProcessImageNameW(p, 0, path, &size); CloseHandle(p);
            if (!named || playerFor(narrow(path)) != who) continue;
            c->GetState(&s); if (s == AudioSessionStateActive) return pid; quiet = pid;
        }
    }
    return quiet;
}

/// An open line to the sound.
struct Line {
    Com<IAudioClient> client; Com<IAudioCaptureClient> capture; HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    static constexpr int rate = 44100;
    ~Line() { if (client) client->Stop(); CloseHandle(ready); }
    bool start() {
        WAVEFORMATEX f{WAVE_FORMAT_PCM, 2, rate, rate * 4, 4, 16, 0};
        HRESULT hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 5000000, 0, &f, nullptr);
        if (SUCCEEDED(hr)) hr = client->SetEventHandle(ready);
        if (SUCCEEDED(hr)) hr = client->GetService(__uuidof(IAudioCaptureClient), capture.any());
        if (SUCCEEDED(hr)) hr = client->Start();
        if (FAILED(hr)) note("cannot listen: %08lx", (unsigned long)hr);
        return SUCCEEDED(hr);
    }
    bool toProgram(DWORD pid) {
        using Activate = HRESULT(WINAPI*)(LPCWSTR, REFIID, PROPVARIANT*, IActivateAudioInterfaceCompletionHandler*, IActivateAudioInterfaceAsyncOperation**);
        static auto activate = reinterpret_cast<Activate>(reinterpret_cast<void*>(GetProcAddress(LoadLibraryExW(L"mmdevapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), "ActivateAudioInterfaceAsync"))); if (!activate) return false;
        LoopbackOf of{1, pid, 0}; PROPVARIANT v{}; v.vt = VT_BLOB; v.blob.cbSize = sizeof of; v.blob.pBlobData = reinterpret_cast<BYTE*>(&of);
        Com<Answer> a; *a.put() = new Answer; Com<IActivateAudioInterfaceAsyncOperation> op; HRESULT hr = activate(oneProgram, __uuidof(IAudioClient), &v, a.get(), op.put()), got = E_FAIL;
        if (FAILED(hr) || WaitForSingleObject(a->done, 3000) != WAIT_OBJECT_0) return false;
        Com<IUnknown> u; if (FAILED(op->GetActivateResult(&got, u.put())) || FAILED(got) || !u || FAILED(u->QueryInterface(__uuidof(IAudioClient), client.any()))) { note("one program's sound is not offered here: %08lx", (unsigned long)got); return false; }
        return start();
    }
    bool toEverything(IMMDeviceEnumerator* all) {
        Com<IMMDevice> d; client.reset(); capture.reset(); return SUCCEEDED(all->GetDefaultAudioEndpoint(eRender, eConsole, d.put())) && SUCCEEDED(d->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, client.any())) && start();
    }
    /// Takes what has come in since last time. False once the line is broken, for example by unplugging headphones.
    bool read(std::vector<float>& to) {
        to.clear(); UINT32 n = 0; HRESULT hr;
        while (SUCCEEDED(hr = capture->GetNextPacketSize(&n)) && n) {
            BYTE* p = nullptr; DWORD flags = 0; if (FAILED(hr = capture->GetBuffer(&p, &n, &flags, nullptr, nullptr))) break;
            auto* s = reinterpret_cast<const int16_t*>(p); for (UINT32 i = 0; i < n; i++) to.push_back(flags & AUDCLNT_BUFFERFLAGS_SILENT ? 0.f : float(s[i * 2] + s[i * 2 + 1]) / 65536);
            if (FAILED(hr = capture->ReleaseBuffer(n))) break;
        }
        return SUCCEEDED(hr);
    }
};

void Ear::drop() { if (run) { run->over = true; run->on = false; SetEvent(run->wake); } run.reset(); }
void Ear::follow(std::optional<Player> p) {
    if (p == player) return;
    player = p; if (!p) { if (run) { run->on = false; SetEvent(run->wake); } return; }       // it lets the bars sink, then ends by itself
    drop(); run = std::make_shared<Run>();
    auto tell = [this, r = run](std::vector<bool> d) { post([this, r, d = std::move(d)] { if (!r->over && onDots) onDots(d); }); };
    background([r = run, who = *p, tell] { listen(r, who, tell); });
}

void Ear::listen(std::shared_ptr<Run> r, Player who, std::function<void(std::vector<bool>)> tell) {
    HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED); Levels levels; std::vector<bool> last(size_t(Levels::width * Levels::height)); std::vector<float> sound; int misses = 0;
    auto show = [&] { auto d = levels.dots(); if (d != last) { last = d; tell(d); } };
    {
        Com<IMMDeviceEnumerator> all; std::unique_ptr<Line> line; CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), all.any());
        while (all && r->on) {
            if (!line) {      // the player may not have made a sound yet
                DWORD pid = findProcess(all.get(), who); auto l = std::make_unique<Line>(); bool one = pid && l->toProgram(pid);
                if (one || (pid && l->toEverything(all.get()))) { line = std::move(l); note("listening to %s", one ? "the music app" : "what the PC plays"); }
                else if (++misses > 6) break;
                else { WaitForSingleObject(r->wake, DWORD(500 << misses)); continue; }
            }
            WaitForSingleObject(r->wake, 62); if (!r->on) break;       // sixteen times a second is enough, however often Windows has sound ready
            if (!line->read(sound)) { note("the sound went away"); line.reset(); if (++misses > 6) break; WaitForSingleObject(r->wake, 500); continue; }
            if (sound.empty()) levels.sink(0.062f); else { levels.hear(sound.data(), int(sound.size()), Line::rate); misses = 0; }
            show();
        }
    }
    while (!r->over && std::find(last.begin(), last.end(), true) != last.end()) { levels.sink(0.062f); show(); WaitForSingleObject(r->wake, 62); }
    if (SUCCEEDED(com)) CoUninitialize();
}
}
