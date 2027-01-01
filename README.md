<div align="center">

<img src="assets/logo.png" width="128" alt="Blody Logo" />

# BLODY

**Ultra-lightweight, Spotify-style desktop music player for Linux & Windows.**  
Built natively in [Blood](https://blood-lang.org/) and powered by YouTube Music — **no subscription, no Electron, no `ffmpeg`.**

[![CI](https://img.shields.io/github/actions/workflow/status/jorrgee23/blody/ci.yml?branch=main&style=flat-square&label=CI&color=8A1C24&labelColor=050505)](https://github.com/jorrgee23/blody/actions)
[![Blood](https://img.shields.io/badge/Blood-0.0.28-D8D2C8?style=flat-square&labelColor=050505)](https://blood-lang.org/)
[![Platform](https://img.shields.io/badge/Platform-Linux%20%7C%20Windows-D8D2C8?style=flat-square&labelColor=050505)](https://github.com/jorrgee23/blody)
[![Binary](https://img.shields.io/badge/Binary-~7.4%20MB-8A1C24?style=flat-square&labelColor=050505)](https://github.com/jorrgee23/blody)
[![Dependencies](https://img.shields.io/badge/Runtime%20Deps-Zero-D8D2C8?style=flat-square&labelColor=050505)](#architecture)

</div>

---

## Why Blody?

Inspired by [Bloodify](https://github.com/awesamarth/bloodify) (macOS-only) and [Mochy Music](https://github.com/realidkroo/Mochy-Music) / [InnerTubeX](https://github.com/MetrolistGroup/innertubex), Blody brings a **native GPU-accelerated, ~7.4 MB** desktop music player to **Linux** and **Windows** with zero external runtime tools required (`ffmpeg` and `yt-dlp` are not needed).

## Download (v0.1.0)

Grab the latest portable build from **[GitHub Releases](https://github.com/jorrgee23/blody/releases/latest)**:

- **Linux (`x86_64` AppImage):**
  ```sh
  chmod +x blody-0.1.0-linux-x86_64.AppImage
  ./blody-0.1.0-linux-x86_64.AppImage
  ```
- **Windows (`x86_64` Portable `.zip`):** unzip `blody-0.1.0-windows-x86_64.zip` and run `blody.exe`.
- Verify downloads with the matching `.sha256` file or `SHA256SUMS.txt`.

## Features

- **Borderless Straight-Edge Design** — Obsidian `#050505`, Void `#0D0D10`, Surface `#17171C`, and `#212128` hover/active separation with zero excess borders, sharp `0px` geometry, high-contrast Warm Bone (`#D8D2C8`) / Soft White (`#F5F5F7`) primary buttons, and crimson (`#8A1C24` / `#A8242E`) resting accents.
- **Dynamic Cover Color Theming** — Extracts the dominant color from the currently playing track's cover art or artist photo (WCAG-clamped to `≥ 4.5:1` contrast against white text) for subtle header gradients and legible progress bar tinting.
- **Live Search-as-You-Type & Deduplication** — Rectangular search bar with debounced live queries (`WEB_REMIX` InnerTube), deduplicated track results, and crisp `480×480` square track cards with play/pause cover badges.
- **Compact Table Views & 2×2 Playlist Mosaics** — Spotify-style track tables in **Liked Songs**, **Playlists**, and **Albums** (`#`, thumbnail + title/artist, album, duration, `♥`), and 2×2 cover mosaics in **Playlists** stored locally at `~/.local/share/blody/library.json` (Linux) or `%APPDATA%\blody\library.json` (Windows) with zero login required.
- **Artist Profiles & Album-Grouped Songs** — Searching an artist or any song by that artist highlights the matching Artist profile card; opening it shows the artist's portrait, all songs organized by album, and smoothly shifts the UI accent color to match the artist's profile photo.
- **Global Top Albums** — Explore shows the most-listened albums globally right now in a 4-column grid; click any album to browse and play its full YouTube Music tracklist.
- **Settings & Real-Time 8-Band Equalizer** — Dedicated gear tab (`E` / `Ctrl + 5`) with lock-free stereo RBJ biquad filtering (`60 Hz – 16 kHz`), soft-clip protection, 6 quick presets (`Plano`, `Graves+`, `Voces`, `Electrónica`, `Rock`, `Noche`), circular **Graves / Medios / Agudos** rotary knobs, 8 straight-edge square frequency sliders, and persistence in `library.json`.
- **Instant 0%–100% Seeking** — Uses YouTube Music HLS audio-only AAC-LC (`128–256 kbps`, skipping spatial `itag 293/294`) decoded natively via embedded `uaac.h` over `miniaudio`, avoiding the 1 MB `HTTP 403` cap on direct unauthenticated streams.
- **Continuous Player Bar, Blody Mini & Vector Icons** — Prominent `Play/Pause` focal control, clean right-side Lyrics / Expand / Mute / Volume group, compact **Blody Mini** window with automatic fallback track selection and a flush `2px` clickable progress bar, and crisp custom canvas vector icons.
- **Fullscreen Player & Real-Time Lyrics** — Click the currently playing song (or press `P`) to open a large centered player with side Previous/Next controls; scroll down (or press `L` / click the Lyrics button) to view synchronized real-time lyrics powered by [LRCLIB](https://lrclib.net/), starting at the current line, freely scrollable and click-to-seek.
- **Smooth Spring Animations & Window Controls** — GPU-accelerated spring transitions for the fullscreen player, Hero ↔ Lyrics view, dynamic accent color crossfades, cover breathing scale, page entrances, and modals, plus minimalist Minimize / Maximize / Close controls (native Win32 minimize/maximize on Windows; compact Mini-Player toggle & fullscreen/maximize on Linux).

## Architecture

| Package | Purpose |
| :--- | :--- |
| [`ytmusic/`](ytmusic/) | Native Blood YouTube Music InnerTube client (`http` + `tls.awslc` + `std.json`) for live search, localized Explore, album tracklists, and seekable HLS audio-only stream resolution. |
| [`sound/`](sound/) | Cross-platform audio engine over [`miniaudio`](https://github.com/mackron/miniaudio) (PipeWire/PulseAudio/ALSA on Linux, WASAPI on Windows), embedded single-header AAC-LC decoder (`uaac.h`), plus pure-Blood WebM/EBML demuxer (`webm.blood`) and vendored portable C99 [`libopus`](https://opus-codec.org/). |
| [`app/blody/`](app/blody/) | GPU-accelerated native desktop UI (`pkg/ui`: Vulkan + Wayland/XCB on Linux, Direct3D 12 + Win32 on Windows), MVU state, background worker channels, dynamic cover color extraction (`theme.blood`), and local JSON library persistence. |

## Keyboard Shortcuts

| Key | Action |
| :--- | :--- |
| `Space` | Play / Pause *(outside text input pages)* |
| `Left` / `Right` | Seek `-5s` / `+5s` |
| `Ctrl + Left` / `Ctrl + Right` | Previous / Next track |
| `Ctrl + Up` / `Ctrl + Down` | Volume Up / Down |
| `M` | Mute / Unmute |
| `S` / `R` | Toggle Shuffle / Repeat |
| `Ctrl + L` or `/` | Open Search |
| `Ctrl + 1` / `2` / `3` / `4` | Search / Liked Songs / Explore / Playlists |
| `E` or `Ctrl + 5` | Settings & 8-band Equalizer |
| `P` | Toggle Fullscreen Player |
| `L` | Toggle Real-Time Lyrics *(in Fullscreen Player)* |
| `?` / `Esc` | Open / Close Shortcuts Overlay or Fullscreen Player |

## Build & Run

Requires **Blood `0.0.28`** ([blood-lang.org](https://blood-lang.org/)). No external media players or CLI tools are needed at runtime.

### Linux

Install `wgpu-native` v29 into `/usr/local` for the Vulkan/Wayland GPU renderer (plus dev packages for Wayland, XCB, xkbcommon, FreeType, HarfBuzz, Fontconfig, and Vulkan), then run:

```sh
./scripts/build-linux.sh
./scripts/install-linux.sh
blody
```

`install-linux.sh` installs the binary to `~/.local/bin/blody`, copies the Blody logo icons (`128×128`, `256×256`, `512×512`) into `~/.local/share/icons/hicolor/`, and installs `~/.local/share/applications/blody.desktop` (`StartupWMClass=blody`) so Wayland/X11 docks and launchers show the Blody icon.

### Windows & Checks

On Windows, `app/blody/blody.ico` (multi-size 16–256 px) is embedded directly into the executable via `app/blody/package.blood`.

```sh
blood check
blood test
blood build --release blody.main -o out/blody
```

GitHub Actions automatically checks and tests both **Linux (`x86_64`)** and **Windows (`x86_64`)** on every push.

### CLI Stream Probe

```sh
blood run blody.probe.main -- "Daft Punk Instant Crush"
```

## Roadmap

- [x] Blood `0.0.28` workspace + Linux & Windows CI
- [x] Native YouTube Music InnerTube search, localized Explore & album browsing
- [x] Zero-dependency HLS AAC-LC playback with full 0%–100% seeking (`uaac.h` + `miniaudio`)
- [x] Minimalist sharp-edge UI, official logo branding & dynamic cover color gradients
- [x] Cover art loading, continuous progress/volume bars & vector icons
- [x] Keyboard shortcuts & shortcuts overlay
- [x] Synchronized LRCLIB lyrics & fullscreen Now Playing view
- [x] Borderless UI redesign, track tables & 2×2 playlist mosaics
- [x] 8-band real-time equalizer with rotary tone knobs & presets
- [x] Automated Linux AppImage & Windows ZIP release workflow
- [ ] On-disk cover art cache
- [ ] System media keys (MPRIS / SMTC)
- [ ] Audio visualizer

## Palette

| Swatch | Name | Hex | Usage |
| :--- | :--- | :--- | :--- |
| ![#050505](https://img.shields.io/badge/-%20-050505?style=flat-square) | **Obsidian** | `#050505` | Logo background |
| ![#0D0D10](https://img.shields.io/badge/-%20-0D0D10?style=flat-square) | **Void** | `#0D0D10` | Main canvas |
| ![#17171C](https://img.shields.io/badge/-%20-17171C?style=flat-square) | **Surface** | `#17171C` | Cards, inputs & player bar |
| ![#D8D2C8](https://img.shields.io/badge/-%20-D8D2C8?style=flat-square) | **Warm Bone** | `#D8D2C8` | Logo stem & wordmark |
| ![#8A1C24](https://img.shields.io/badge/-%20-8A1C24?style=flat-square) | **Blody Crimson** | `#8A1C24` | Logo accent & resting theme |

---

<div align="center">

<sub>Inspired by <a href="https://github.com/awesamarth/bloodify">Bloodify</a> · Built with <a href="https://blood-lang.org/">Blood</a></sub>

</div>
