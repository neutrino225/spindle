# Spindle for Windows

The same turntable as the Mac app, on the Windows desktop behind your icons. It follows Spotify and Apple Music.

**This is a beta.** It has been tested on Windows with a stand-in player, not yet with the real Spotify or Apple Music.

## Build

```bash
./windows/build.sh        # build/Spindle-Setup.exe
./windows/build.sh test   # the tests, on this computer
```

Needs MinGW-w64 on Linux or a Mac, or Docker, which fetches it the first time. The rooms are copied from `app/Sources/Spindle/Resources`.

## Use

Open `Spindle-Setup.exe` and press *Install*. It needs no administrator and goes into your own account. To update, open a newer one; to remove it, use *Settings > Apps*. The record icon by the clock has the rooms and the settings. The menu and the installer follow Windows between light and dark.
*Check for Updates* in the menu asks GitHub for a newer version right away. If there is one, it downloads the new setup, checks it and opens it. The app also asks about once a day by itself and then only puts a dot on the icon and a row in the menu. It installs nothing unasked unless *Install Updates Automatically* is on. For Windows 10 (1809 or later) and 11, 64-bit.
The app is not signed, so Windows asks before opening it the first time: *More info*, then *Run anyway*.

## How it works

C++ and the parts built into Windows, so there is nothing to install and no browser or runtime in memory. Windows' own compositor (DirectComposition) keeps the pictures and plays the movement, so the app sleeps between songs.

| | |
|---|---|
| `src/core` | Music, motion, the scene, the dot display and the menu drawing. Knows nothing about Windows, so it is tested on any computer. |
| `src/app` | The desktop window, compositor, media sessions, tray icon and menu. |
| `src/setup` | The installer, which also updates and removes. `/S` runs it without a window. |
| `tools/pack.py` | Packs the app into the installer. |
| `tests/tests.cpp` | The tests. |
| `tests/compare.cpp` | Draws a whole room and compares it with a picture from the Mac app. |
| `tests/library.ps1`, `tests/releases.ps1` | Stand-ins for lrclib.net and GitHub, for `check.ps1`. |
| `tests/check.ps1` | Installs the real app on a Windows machine, plays it music, takes pictures, measures it and removes it. Runs in the Windows workflow. |

To see what the app is doing, set `SPINDLE_LOG` to a file name before opening it.

MIT licence, like the rest of Spindle.
