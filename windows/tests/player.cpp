// A stand-in for Spotify that makes no sound, for tests/check.ps1. Built on Windows with Microsoft's own headers,
// so it also checks the media interfaces the app declares by hand. Reads lines: play TITLE|ARTIST|COVER, at SECONDS OF_SECONDS, resume, pause, quit.
// It says where it is only when told to, as real players do.
//   cl /std:c++20 /EHsc /utf-8 player.cpp /Fe:Spotify.exe
#include <windows.h>
#include <shobjidl.h>
#include <systemmediatransportcontrolsinterop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <iostream>
#include <string>
#include <thread>
#pragma comment(lib, "windowsapp")
#pragma comment(lib, "user32")
#pragma comment(lib, "shell32")
using namespace winrt; using namespace Windows::Media;
// The ids that src/app/media.cpp writes out by hand.
template <class Args> bool isId(guid const& id) { return guid_of<Windows::Foundation::TypedEventHandler<Control::GlobalSystemMediaTransportControlsSession, Args>>() == id; }
static bool idsAreRight() {
    return isId<Control::TimelinePropertiesChangedEventArgs>({0xe8bf62af, 0xfac1, 0x5fff, {0x90, 0x53, 0x0b, 0xf1, 0x91, 0xae, 0x77, 0x7e}}) && isId<Control::MediaPropertiesChangedEventArgs>({0x0f2ce2b7, 0xafa7, 0x5ed0, {0x8c, 0xb6, 0x8c, 0x40, 0xcf, 0x9b, 0x3a, 0x5f}});
}
int main() {
    if (!idsAreRight()) { std::cout << "the ids in media.cpp are wrong" << std::endl; return 1; }
    init_apartment(); SetCurrentProcessExplicitAppUserModelID(L"Spotify.exe");
    HWND w = CreateWindowExW(0, L"STATIC", L"player", WS_OVERLAPPED, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr);      // never shown
    SystemMediaTransportControls c{nullptr}; auto make = get_activation_factory<SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
    check_hresult(make->GetForWindow(w, guid_of<SystemMediaTransportControls>(), put_abi(c)));
    c.ButtonPressed([](SystemMediaTransportControls const& me, SystemMediaTransportControlsButtonPressedEventArgs const& e) {
        if (e.Button() == SystemMediaTransportControlsButton::Play) me.PlaybackStatus(MediaPlaybackStatus::Playing); else if (e.Button() == SystemMediaTransportControlsButton::Pause) me.PlaybackStatus(MediaPlaybackStatus::Paused);
    });
    c.IsPlayEnabled(true); c.IsPauseEnabled(true); c.IsEnabled(true); DWORD main = GetCurrentThreadId();
    std::thread([c, main] {
        init_apartment(); std::string line;
        while (std::getline(std::cin, line) && line.rfind("quit", 0) != 0) try {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("play ", 0) == 0) {
                line = line.substr(5); size_t a = line.find('|'), b = line.find('|', a + 1); auto d = c.DisplayUpdater(); d.Type(MediaPlaybackType::Music);
                d.MusicProperties().Title(to_hstring(line.substr(0, a))); d.MusicProperties().Artist(to_hstring(line.substr(a + 1, b - a - 1)));
                d.Thumbnail(Windows::Storage::Streams::RandomAccessStreamReference::CreateFromFile(Windows::Storage::StorageFile::GetFileFromPathAsync(to_hstring(line.substr(b + 1))).get()));
                d.Update(); c.PlaybackStatus(MediaPlaybackStatus::Playing);
            } else if (line.rfind("at ", 0) == 0) {
                auto seconds = [](double s) { return Windows::Foundation::TimeSpan(static_cast<long long>(s * 1e7)); }; size_t n = 0; double at = std::stod(line.substr(3), &n), end = std::stod(line.substr(3 + n));
                SystemMediaTransportControlsTimelineProperties t; t.StartTime(seconds(0)); t.MinSeekTime(seconds(0)); t.EndTime(seconds(end)); t.MaxSeekTime(seconds(end)); t.Position(seconds(at)); c.UpdateTimelineProperties(t);
            } else if (line == "resume") c.PlaybackStatus(MediaPlaybackStatus::Playing);
            else if (line == "pause") c.PlaybackStatus(MediaPlaybackStatus::Paused);
            std::cout << "ok" << std::endl;
        } catch (hresult_error const& e) { std::cout << "failed " << to_string(e.message()) << std::endl; }
        PostThreadMessageW(main, WM_QUIT, 0, 0);
    }).detach();
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m); return 0;
}
