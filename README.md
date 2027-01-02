<div align="center">

<img src="logo/icon.png" width="128" alt="">

# Spindle

**A record player that lives on your Mac's desktop and plays along with Spotify and Apple Music.**

[**Download for Mac**](https://github.com/neutrino225/spindle/releases/latest/download/Spindle.dmg) &nbsp; | &nbsp; [**Download for Windows (beta)**](https://github.com/neutrino225/spindle/releases/latest/download/Spindle-Setup.exe) &nbsp; | &nbsp; [Website](https://spindleapp.vercel.app/) &nbsp; | &nbsp; [What's new](CHANGELOG.md)

[![Build](https://github.com/neutrino225/spindle/actions/workflows/build.yml/badge.svg)](https://github.com/neutrino225/spindle/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/neutrino225/spindle?color=7f372b)](https://github.com/neutrino225/spindle/releases/latest)
![macOS 14 or later](https://img.shields.io/badge/macOS-14%2B-1f0e0b)

<img src="docs/rainy-night.jpg" alt="A turntable under a desk lamp by a rainy window at night, with Bill Withers' Just As I Am beside it and the song title glowing on its front">

</div>

Press play and the needle drops. Your album leans beside the player and becomes the label on the record, and the song title glows on the front. It all sits behind your windows and icons, and clicks pass straight through.

## Pick a room

| Golden Hour | Lamplight |
|:---:|:---:|
| ![The turntable in low evening sun](docs/golden-hour.jpg) | ![The turntable beside a glowing lamp](docs/lamplight.jpg) |

Rainy Night is the one at the top. Switch any time from Spindle's icon in the menu bar.

## Lyrics

Turn on **Show Lyrics** in the menu and the words appear in the room, line by line: written on the misted window in Rainy Night, and as light on the desk or wall in Golden Hour and Lamplight. On a Mac they move aside for your widgets. Songs without timed lyrics show none. Many languages work, and Hindi, Punjabi, Urdu and other South Asian songs are shown in English letters when the library has them that way.

## Install

You need an Apple silicon Mac with macOS 14 or later.

1. [Download Spindle](https://github.com/neutrino225/spindle/releases/latest/download/Spindle.dmg), open it, and drag it to Applications.
2. Open Spindle. Your Mac will say it doesn't know the app, because Apple hasn't checked it yet. Click **Done**.
3. In **System Settings > Privacy & Security**, scroll down and click **Open Anyway**.
4. Play something, and click **Allow** when your Mac asks. That's how Spindle sees the song and its cover.

**On Windows (beta):** you need 64-bit Windows 10 (1809 or later) or 11. Open [Spindle-Setup.exe](https://github.com/neutrino225/spindle/releases/latest/download/Spindle-Setup.exe). If Windows warns you about an unknown app, click **More info**, then **Run anyway**.

## The needle

Click the arm on your desktop to lift it, and Spotify or Apple Music pauses. Click it again and it lands, and the music plays on. It only takes clicks where you can see it, under all your windows. On a Mac, a desktop icon lying right on the arm can't be clicked there, so move it aside.

You hear a soft crackle as it lands. To switch it off, use **Needle Drop Sound** in the menu. If you press play in your music app instead, the crackle lies quietly over the start of the song.

## Visualizer

Turn on **Show Visualizer** in the menu and ten small bars move with the music at the end of the turntable's display. It's off until you ask for it, and moves only while the record turns. On a Mac it needs macOS 14.4 or later and listens only to Spotify or Apple Music. Older versions of Windows can't pick out one app, so there it measures everything the PC plays. The sound is never kept or sent.

## Send a record

While a song plays, choose **Send This Record** in the menu, write a few words on the sticky note and send the link to anyone. When they open it, your note lands on the sleeve on their desktop, and it's there again each time the song plays. Without Spindle they still see your note and the cover on a web page, and can play the song in Spotify or Apple Music. The note is locked in your browser before it is stored, and only the link can unlock it.

Records you're sent are kept under **Records for You** until you throw them away. If one arrives while something else is playing, it waits there and doesn't interrupt.

## Updating

Choose **Check for Updates** in the menu to look right away. Spindle tells you if you're up to date. If there's a new version, it downloads it from GitHub, checks the file and installs it when you press *Update*.

Spindle also looks by itself about once a day. When a new version is out, the record icon gets a dot and the menu offers it. With **Install Updates Automatically** on, it goes in by itself once the music stops. On a Mac, macOS may ask you to allow Spotify or Apple Music again afterwards.

## Easy on your battery

| | |
|---|---|
| **Processor** | About 0.1% of one core for Spindle itself, averaged over ten minutes of normal use on an M5 Mac |
| **Visualizer, if you turn it on** | About 1% of one core while the record turns |
| **Memory** | About 40 MB |
| **Plugged in** | Spins all song long |
| **On battery** | Spins for ten seconds, then rests |
| **Paused, covered, locked or in Low Power Mode** | Nothing moves |

While a record spins, macOS does some extra drawing of its own: roughly 6% of one core in our tests, though the readings were noisy.

## Good to know

- **Screens:** it uses one display, your external monitor if there is one and your computer's own if not. With several monitors, it uses one that isn't your main screen.
- **Privacy:** no account and no tracking. It reads only what's playing, and goes online only to fetch covers. Lyrics are off until you turn them on; then each song's title, artist, album and length are sent to [lrclib.net](https://lrclib.net/), a free library, to find its words. About once a day it asks GitHub if there's a new version, and you can turn that off in the menu.
- **Reduce Motion:** the record stays still and the cover still changes.
- **Apple Music:** it's supported but less tested than Spotify. Songs streamed from outside your library may show a plain paper sleeve. [Tell us](https://github.com/neutrino225/spindle/issues/new/choose) how it goes.

## How it works

The rooms are modelled and lit in Blender once, then exported as layers that record how much light each part receives. For each album, Spindle lights your cover to match the room and hands macOS a still picture. After that only the label turns, using Core Animation, so the app has almost nothing to do.

Spotify and Apple Music announce song changes themselves, so nothing is polled and there's nothing to sign in to.

| Folder | What's in it |
|---|---|
| [`app`](app) | The Mac app, in Swift with no third-party packages |
| [`windows`](windows) | The Windows app, in C++. A beta |
| [`scene`](scene) | The Blender scripts that build and export the rooms |
| [`site`](site) | The website |
| [`logo`](logo) | The icon |

## Build it yourself

You need Xcode 26 or later.

```bash
git clone https://github.com/neutrino225/spindle.git
cd spindle
./app/build.sh
open app/build/Spindle.app
```

Run the tests with `cd app && swift test`. To change a room, see [`scene/README.md`](scene/README.md).

## Thanks

Spindle was inspired by **[Vinyl for Mac](https://www.vinylformac.com/)** by [Shiv Shanmugam](https://shivshanmugam.com/), especially its "After Hours" scene. Vinyl is a polished app with more scenes and synced lyrics, so **if you like this idea, go and see it.** Spindle is a separate project, isn't affiliated with Vinyl, and shares none of its code or images.

- **Views:** [City of lights](https://commons.wikimedia.org/wiki/File:City_of_lights_(Unsplash).jpg) by Luca Bravo and [Union Street](https://commons.wikimedia.org/wiki/File:Union_Street,_Park_Slope,_Brooklyn.jpg) by CityLimitsJunction, both CC0.
- **Models and textures:** [Poly Haven](https://polyhaven.com/), CC0.
- **Album covers in the pictures:** from [Wikimedia Commons](https://commons.wikimedia.org/wiki/Category:Covers_of_music_albums_by_artist), public domain in the United States. The artists and labels have no connection with Spindle.

Spotify and Apple Music are trademarks of their owners, who have no connection with Spindle either.

## Licence

Spindle is free to use, change and share under the [MIT licence](LICENSE). The album covers in the pictures aren't part of that: they belong to their artists and labels where they're still under copyright.
