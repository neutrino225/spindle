# Spindle for Windows

The same turntable as the Mac app, on the Windows desktop behind your icons. It follows Spotify and Apple Music.

**Not released yet.** It builds and its tests pass, but it has not been run on a real Windows PC.

## Build

```bash
./windows/build.sh        # build/Spindle-windows.zip
./windows/build.sh test   # the tests, on this computer
```

Needs MinGW-w64 on Linux or a Mac, or Docker, which fetches it the first time. The rooms are copied from `app/Sources/Spindle/Resources`.

## Use

Unzip it anywhere and open `Spindle.exe`. The record icon by the clock has the rooms and the settings. For Windows 10 (1809 or later) and 11, 64-bit.
The app is not signed, so Windows asks before opening it the first time: *More info*, then *Run anyway*.

## How it works

C++ and the parts built into Windows, so there is nothing to install and no browser or runtime in memory. Windows' own compositor (DirectComposition) keeps the pictures and plays the movement, so the app sleeps between songs.

| | |
|---|---|
| `src/core` | Music, motion, the scene, the dot display and the menu drawing. Knows nothing about Windows, so it is tested on any computer. |
| `src/app` | The desktop window, compositor, media sessions, tray icon and menu. |
| `tests/tests.cpp` | The tests. |
| `tests/compare.cpp` | Draws a whole room and compares it with a picture from the Mac app. |
| `tests/check.ps1` | Opens the real app on a Windows machine, takes pictures and measures it. Runs in the Windows workflow. |

To see what the app is doing, set `SPINDLE_LOG` to a file name before opening it.

MIT licence, like the rest of Spindle.
