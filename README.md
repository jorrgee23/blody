<div align="center">

<img src="assets/logo.png" width="120" alt="Blody Logo" />

# B L O D Y

**Ultra-lightweight, native GPU-accelerated music player for Linux & Windows.**<br />
Written in [Blood](https://blood-lang.org/) `0.0.28` · Powered by YouTube Music · **No Electron · No `ffmpeg` · No `yt-dlp`**

<br />

[![Release](https://img.shields.io/badge/Release-v0.5.1-A8242E?style=flat-square&labelColor=050505)](https://github.com/jorrgee23/blody/releases/latest)
[![CI](https://img.shields.io/github/actions/workflow/status/jorrgee23/blody/ci.yml?branch=main&style=flat-square&label=CI&color=A8242E&labelColor=050505)](https://github.com/jorrgee23/blody/actions)
[![Blood](https://img.shields.io/badge/Blood-0.0.28-D8D2C8?style=flat-square&labelColor=050505)](https://blood-lang.org/)
[![Platform](https://img.shields.io/badge/Platform-Linux%20%7C%20Windows-D8D2C8?style=flat-square&labelColor=050505)](https://github.com/jorrgee23/blody/releases/latest)
[![Binary](https://img.shields.io/badge/Binary-~7.9%20MB-A8242E?style=flat-square&labelColor=050505)](https://github.com/jorrgee23/blody/releases/latest)
[![License](https://img.shields.io/badge/License-MIT-D8D2C8?style=flat-square&labelColor=050505)](LICENSE)

<br />

**[Download](#download-v051)** · **[Footprint](#at-a-glance)** · **[Features](#features)** · **[Shortcuts](#keyboard-shortcuts--controls)** · **[Architecture](#architecture)** · **[Build](#build-from-source)** · **[Palette](#palette)**

</div>

---

> [!NOTE]
> Blody is an independent, unofficial project and is **not affiliated with, endorsed by, or associated with YouTube, Google, or Spotify**. Use at your own risk in accordance with applicable terms of service.

## Download (`v0.5.1`)

Grab the latest portable build from **[GitHub Releases](https://github.com/jorrgee23/blody/releases/latest)**:

| Platform | Package | Quick Start |
| :--- | :--- | :--- |
| **Linux** (`x86_64`) | `blody-0.5.1-linux-x86_64.AppImage` | `chmod +x blody-0.5.1-linux-x86_64.AppImage && ./blody-0.5.1-linux-x86_64.AppImage` |
| **Windows** (`x86_64`) | `blody-0.5.1-windows-x86_64.zip` | Unzip and run `blody.exe` *(no console window, native Direct3D 12)* |

Verify downloads with the matching `.sha256` file or `SHA256SUMS.txt`.

## At a Glance

Inspired by [Bloodify](https://github.com/awesamarth/bloodify) (macOS-only) and [Mochy Music](https://github.com/realidkroo/Mochy-Music) / [InnerTubeX](https://github.com/MetrolistGroup/innertubex), Blody brings a **fast, borderless, straight-edge desktop player** to Linux and Windows with zero external runtime media tools.

| Metric | Value |
| :--- | :--- |
| **Release binary** | `~7.9 MB` *(native executable, zero webview/Electron)* |
| **Memory (Linux)** | `~40–151 MB` *(RSS varies with GPU driver & loaded Vulkan/`wgpu-native` textures)* |
| **Memory (Windows)** | `~150 MB` *(includes D3D12/DXGI driver, WinRT SMTC & DirectWrite DLLs)* |
| **GPU texture cache** | Bounded to **128 covers** with automatic oldest-first `release_image` eviction |
| **On-disk cover cache** | Capped at **200 MB** (`~/.cache/blody/covers/` · `%LOCALAPPDATA%\blody\cache\covers\`) |
| **Idle CPU** | `~1%` *(animation timer pauses automatically when idle)* |
| **Automated tests** | **45 / 45 passing** (`blood check --all-errors && blood test`) |
| **External CLI deps** | **None** *(no `ffmpeg`, no `yt-dlp`)* |

> To display a live screenshot here, add `assets/screenshot.png` and embed it with `![Blody Screenshot](assets/screenshot.png)`.

## Features

### Audio & Playback

- **3-Second Simultaneous Equal-Power Crossfade** — Smooth `cos`/`sin` equal-power mixer directly inside `blody_sound.c`: outgoing tracks fade out over the final ~3 seconds while the next track starts simultaneously and fades in, preserving EQ and soft-clipping across the blend. Manual skips stay instant.
- **Native HLS AAC-LC Engine** — Streams audio-only YouTube Music HLS **AAC-LC (`128–256 kbps`, `44.1 kHz`)** decoded via embedded `uaac.h` over `miniaudio` (skipping non-ADTS spatial `itag 293/294`), with automatic multi-client InnerTube fallback (`VISIONOS` → `IOS` → `ANDROID_VR`), studio-version duration matching, and a dismissible error banner if a stream fails.
- **Real-Time 8-Band Equalizer** — Dedicated **Ecualizador** tab (`E` / `Ctrl + 5`) with lock-free stereo RBJ biquad filtering (`60 Hz`, `150 Hz`, `400 Hz`, `1 kHz`, `2.5 kHz`, `6 kHz`, `12 kHz`, `16 kHz`), soft-clip guard, 6 presets (`Plano`, `Graves+`, `Voces`, `Electrónica`, `Rock`, `Noche`), **Graves / Medios / Agudos** rotary knobs, 8 straight-edge vertical faders, mouse-wheel tuning, and double-click / button reset to `0 dB`.
- **Gapless Next-Track Preloading** — Preloads the upcoming track's manifest and first audio segment in the background for seamless transitions.

### Interface & Fluid Interactions

- **Borderless Straight-Edge Aesthetic** — Obsidian `#050505`, Void `#0D0D10`, Surface `#17171C`, and `#212128` hover/active separation with sharp `0px` geometry (except the 3 rotary EQ dials), crimson (`#A8242E`) left-bar indicators, and high-contrast Warm Bone (`#D8D2C8`) / Soft White (`#F5F5F7`) primary buttons.
- **Dynamic Cover Color Theming** — Extracts dominant artwork colors (WCAG-clamped to `≥ 4.5:1` contrast) with smooth GPU RGB crossfade washes on headers, artist banners, and the fullscreen player, keeping progress bars strictly on Blody Crimson.
- **Dual Song Action Menus (All Tabs)** — Works across `Me gustas`, `Recientes`, `Búsqueda`, `Álbum`, `Mis listas`, `Categorías`, `Artista`, and `Cola`:
  - **Hover (`600 ms`):** Opens a compact, cursor-anchored **miniature floating menu** with crisp vector icons (**Add / Remove from Queue**, **Add to Playlist**, **Like / Unlike**, **Fullscreen**). Automatically closes when moving onto another song or leaving the menu — no `✕` needed.
  - **Right-click / `⋯`:** Opens the full centered modal menu with **Play Next**, **Add / Remove from Queue**, **Like / Unlike**, **Fullscreen**, **Go to Album**, **Go to Artist**, and quick playlist selector.
- **Smooth Click & Mouse-Drag on Every Slider** — Direct click-to-jump and continuous drag on:
  - Song progress bars *(with 1:1 live thumb and timestamp preview before committing the seek on release)*
  - Volume bars *(plus **scroll wheel `±5%`**)*
  - Blody Mini's flush `2px` bottom progress bar
  - All 8 vertical EQ faders and 3 rotary tone knobs
- **Player Bar Quick Actions & `300 ms` Tooltips** — Direct **Like**, **Add to Playlist**, and **Add / Remove from Queue** buttons beside the active track on the bottom bar, plus clean `300 ms` hover tooltips explaining every icon in the Player Bar and Fullscreen Player.
- **Responsive Grids & Queue Panel** — Spring-animated slide-in right-side **Cola** panel (`Q`) with reorderable **A continuación** (priority queue) and context list (`↑` / `↓`, remove, clear, `Prev` history recall). Album and playlist cover grids dynamically resize and clip cleanly whenever the queue panel opens or the window shrinks.
- **Fullscreen Player, Dimmed Lyrics & Blody Mini** — Snappy transition (`P`) into a centered large-cover player with synchronized LRCLIB lyrics (`L`), dimmed inactive lines, header fades, and a compact **Blody Mini** window (`Ctrl + M`).

### Discovery, Library & System Integration

- **Live Debounced Search (`300 ms`)** — Auto-focuses on open (`Ctrl+L` / `/`), inline `×` clear button, last **8 recent searches** saved locally, preserves previous results while loading, discards stale responses, deduplicates identical tracks, and highlights matching artist profiles.
- **Mood Categories, Global Explore & Progressive Artists** — Empty **Búsqueda** opens 2-column mood/genre tiles with tilted album art (`Ejercicio`, `Calma`, `Dormir`, `Fiesta`, `Gaming`, `Romance`, `Concentración`, `Tristeza`, `Viaje`, `Éxitos`). **Explorar** tracks global most-played albums. Artist pages stream album-grouped tracklists progressively.
- **Library, 2×2 Mosaics & Session Restore** — Liked Songs, **Recientes**, Albums, and **Mis listas** with a live **3-bar animated equalizer** on the active track (freezes on pause), auto-generated **2×2 mosaics** from the first 4 unique covers, centered empty states, feedback toasts, and full session restore (last view, track, position, queue, `up_next`, volume, mute, shuffle, repeat, EQ) saved paused to `~/.local/share/blody/library.json` (Linux) or `%APPDATA%\blody\library.json` (Windows).
- **System Media Keys & Clean Resource Teardown** — **MPRIS2** over D-Bus on Linux (`org.mpris.MediaPlayer2.blody` with interpolated position, `Seeked`, `Introspect`, cached `file://` cover art) and **Windows SMTC** (metadata, thumbnail URI, timeline seek, `WM_HOTKEY`), with full COM/WinRT/D-Bus handle cleanup on shutdown and zero memory leaks.

## Keyboard Shortcuts & Controls

| Key / Action | Effect |
| :--- | :--- |
| `Space` | Play / Pause *(outside text input pages)* |
| `Left` / `Right` | Seek `-5s` / `+5s` |
| `Ctrl + Left` / `Ctrl + Right` | Previous / Next track |
| `Ctrl + Up` / `Ctrl + Down` | Volume Up / Down |
| `Scroll` *(on volume or EQ)* | Adjust volume `±5%` or EQ band/knob |
| `Double-click` *(on EQ)* | Reset band or knob to `0 dB` |
| `M` | Mute / Unmute |
| `S` / `R` | Toggle Shuffle / Repeat |
| `Q` | Toggle Queue Panel (`A continuación`) |
| `Hover 600 ms` *(on song)* | Miniature cursor-anchored quick menu *(auto-closes on next song)* |
| `Right-click` / `⋯` *(on song)* | Full song actions modal & playlist picker |
| `Hover 300 ms` *(on icons)* | Tooltip explaining the control |
| `Ctrl + L` or `/` | Open & focus Search |
| `Ctrl + 1` / `2` / `3` / `4` | Search / Liked Songs / Explore / Playlists |
| `Ctrl + 6` | Recent Tracks (`Recientes`) |
| `E` or `Ctrl + 5` | 8-Band Equalizer (`Ecualizador`) |
| `P` | Toggle Fullscreen Player |
| `L` | Toggle Real-Time Lyrics *(in Fullscreen Player)* |
| `Ctrl + M` | Toggle Blody Mini |
| `?` / `Esc` | Open / Close Shortcuts, Menus, or Fullscreen Player |

## Architecture

| Package | Responsibility |
| :--- | :--- |
| [`ytmusic/`](ytmusic/) | Native Blood YouTube Music InnerTube client (`http` + `tls.awslc` + `std.json`) for debounced search, global Explore, album tracklists, artist profiles, LRCLIB lyrics, and multi-client HLS AAC-LC resolution. |
| [`sound/`](sound/) | Cross-platform audio engine over [`miniaudio`](https://github.com/mackron/miniaudio) (PipeWire/PulseAudio/ALSA on Linux, WASAPI on Windows), lock-free 8-band RBJ biquad EQ & **3 s equal-power crossfade mixer** (`blody_sound.c`), embedded **AAC-LC** decoder (`uaac.h` / `blody_aac.c`), vendored C99 `libopus`, and pure-Blood WebM demuxer (`webm.blood`). |
| [`app/blody/`](app/blody/) | GPU-accelerated native UI (`pkg/ui`: Vulkan + `wgpu-native` v29 on Linux, Direct3D 12 + Win32 on Windows), MVU state, background worker channels, hover-dwell/tooltip overlays, MPRIS2/SMTC (`blody_media.c`), window controls (`blody_window.c`), bounded disk + GPU cover cache (`covers.blood`), cover color extraction (`theme.blood`), and JSON persistence (`library.blood`). |

## Build from Source

Requires **Blood `0.0.28`** ([blood-lang.org](https://blood-lang.org/)). Zero external media players or CLI tools are needed at runtime.

### Linux (`x86_64`)

Install development packages and **`wgpu-native` v29.0.1.1** into `/usr/local` (pre-bundled inside the AppImage):

```sh
sudo apt-get install -y \
  clang lld pkg-config \
  libwayland-dev libxcb1-dev libxkbcommon-dev \
  libfreetype-dev libharfbuzz-dev libfontconfig1-dev \
  libvulkan-dev libasound2-dev

curl -fsSL "https://github.com/gfx-rs/wgpu-native/releases/download/v29.0.1.1/wgpu-linux-x86_64-release.zip" -o /tmp/wgpu.zip
unzip -q /tmp/wgpu.zip -d /tmp/wgpu
sudo cp -r /tmp/wgpu/include/webgpu /usr/local/include/
sudo cp /tmp/wgpu/lib/libwgpu_native.* /usr/local/lib/
sudo ldconfig

./scripts/build-linux.sh
./scripts/install-linux.sh
blody
```

`install-linux.sh` installs `~/.local/bin/blody`, copies the app icons (`128×128`, `256×256`, `512×512`) to `~/.local/share/icons/hicolor/`, and installs `~/.local/share/applications/blody.desktop` (`StartupWMClass=blody`).

### Windows (`x86_64`)

Uses native **Direct3D 12** (no `wgpu-native` required) and embeds `app/blody/blody.ico` (16–256 px) automatically via `app/blody/package.blood`.

Prerequisites: **LLVM (`clang.exe` / `lld-link.exe`)**, **Visual Studio Build Tools (MSVC + Windows SDK)**, and **Blood `0.0.28`**:

```powershell
Invoke-WebRequest -Uri "https://raw.githubusercontent.com/anomalyco/blood/HEAD/tools/install/install.ps1" -OutFile install.ps1
pwsh -File install.ps1 -Version 0.0.28

blood check --all-errors
blood test
blood build --release blody.main -o out\blody.exe
.\out\blody.exe
```

### Tests & CLI Stream Probe

```sh
blood check --all-errors
blood test
blood run blody.probe.main -- "Daft Punk Instant Crush"
```

## Palette

| Swatch | Name | Hex | Usage |
| :--- | :--- | :--- | :--- |
| ![#050505](https://img.shields.io/badge/-%20-050505?style=flat-square) | **Obsidian** | `#050505` | Sidebar & logo background |
| ![#0D0D10](https://img.shields.io/badge/-%20-0D0D10?style=flat-square) | **Void** | `#0D0D10` | Main canvas |
| ![#17171C](https://img.shields.io/badge/-%20-17171C?style=flat-square) | **Surface** | `#17171C` | Cards, inputs, menus & player bar |
| ![#D8D2C8](https://img.shields.io/badge/-%20-D8D2C8?style=flat-square) | **Warm Bone** | `#D8D2C8` | Primary buttons & wordmark |
| ![#A8242E](https://img.shields.io/badge/-%20-A8242E?style=flat-square) | **Blody Crimson** | `#A8242E` | Active bar, progress bar, tooltips & EQ accent |

## License

Licensed under the [MIT License](LICENSE).

---

<div align="center">

<sub><b>BLODY</b> · Inspired by <a href="https://github.com/awesamarth/bloodify">Bloodify</a> · Built with <a href="https://blood-lang.org/">Blood</a></sub>

</div>
