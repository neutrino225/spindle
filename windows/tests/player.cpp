// A stand-in for Spotify that makes no sound, for tests/check.ps1. Built on Windows with Microsoft's own headers,
// so it also checks the media interfaces the app declares by hand. Reads lines: play TITLE|ARTIST|COVER, pause, quit.
//   cl /std:c++20 /EHsc /utf-8 player.cpp /Fe:Spotify.exe
#include <windows.h>
#include <shobjidl.h>
#include <systemmediatransportcontrolsinterop.h>
#include <winrt/Windows.Foundation.h>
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
int main() {
    init_apartment(); SetCurrentProcessExplicitAppUserModelID(L"Spotify.exe");
    HWND w = CreateWindowExW(0, L"STATIC", L"player", WS_OVERLAPPED, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr);      // never shown
    SystemMediaTransportControls c{nullptr}; auto make = get_activation_factory<SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
    check_hresult(make->GetForWindow(w, guid_of<SystemMediaTransportControls>(), put_abi(c)));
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
            } else if (line == "pause") c.PlaybackStatus(MediaPlaybackStatus::Paused);
            std::cout << "ok" << std::endl;
        } catch (hresult_error const& e) { std::cout << "failed " << to_string(e.message()) << std::endl; }
        PostThreadMessageW(main, WM_QUIT, 0, 0);
    }).detach();
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m); return 0;
}
