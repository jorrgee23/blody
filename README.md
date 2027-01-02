<div align="center">

<img src="assets/logo.png" width="128" alt="Blody Logo" />

# BLODY

**Lightweight, native desktop music player for Linux & Windows.**  
Built in [Blood](https://blood-lang.org/) `0.0.28` and powered by YouTube Music — **no Electron, no `ffmpeg`, no `yt-dlp`.**

[![CI](https://img.shields.io/github/actions/workflow/status/jorrgee23/blody/ci.yml?branch=main&style=flat-square&label=CI&color=8A1C24&labelColor=050505)](https://github.com/jorrgee23/blody/actions)
[![Blood](https://img.shields.io/badge/Blood-0.0.28-D8D2C8?style=flat-square&labelColor=050505)](https://blood-lang.org/)
[![Platform](https://img.shields.io/badge/Platform-Linux%20%7C%20Windows-D8D2C8?style=flat-square&labelColor=050505)](https://github.com/jorrgee23/blody)
[![Binary](https://img.shields.io/badge/Binary-7.9%20MB-8A1C24?style=flat-square&labelColor=050505)](https://github.com/jorrgee23/blody)
[![License](https://img.shields.io/badge/License-MIT-D8D2C8?style=flat-square&labelColor=050505)](LICENSE)

</div>

> **Disclaimer:** Blody is an independent, unofficial project and is **not affiliated with, endorsed by, or associated with YouTube, Google, or Spotify**. Use at your own risk in accordance with applicable terms of service.

---

## Download (v0.3.0)

Grab the latest portable build from **[GitHub Releases](https://github.com/jorrgee23/blody/releases/latest)**:

- **Linux (`x86_64` AppImage):**
  ```sh
  chmod +x blody-0.3.0-linux-x86_64.AppImage
  ./blody-0.3.0-linux-x86_64.AppImage
  ```
- **Windows (`x86_64` Portable `.zip`):** unzip `blody-0.3.0-windows-x86_64.zip` and run `blody.exe`.
- Verify downloads with the matching `.sha256` file or `SHA256SUMS.txt`.

## Why Blody?

Inspired by [Bloodify](https://github.com/awesamarth/bloodify) (macOS-only) and [Mochy Music](https://github.com/realidkroo/Mochy-Music) / [InnerTubeX](https://github.com/MetrolistGroup/innertubex), Blody delivers a **native GPU-accelerated (`7.9 MB` binary)** desktop music player for **Linux** and **Windows** with zero external runtime CLI dependencies (`ffmpeg` and `yt-dlp` are not required).

### Measured Footprint (Linux `x86_64`, Vulkan/Wayland)

| Metric | Measured Value |
| :--- | :--- |
| Release binary size (`out/blody`) | `7.9 MB` |
| Resident memory (RSS, Explore view with 21 covers loaded) | `~151 MB` (`154,872 KB`) *(includes Vulkan/`wgpu-native` driver allocations and GPU textures)* |
| External runtime media tools (`ffmpeg`, `yt-dlp`) | None |

> Add your own desktop screenshot at `assets/screenshot.png` and embed it here: `![Blody Screenshot](assets/screenshot.png)`.

## Features

- **Borderless Straight-Edge Design** — Obsidian `#050505`, Void `#0D0D10`, Surface `#17171C`, and `#212128` hover/active separation with zero excess borders, sharp `0px` geometry (except the 3 rotary EQ dials), crimson (`#A8242E`) left-bar navigation indicators, and high-contrast Warm Bone (`#D8D2C8`) / Soft White (`#F5F5F7`) primary buttons.
- **Dynamic Cover Color Theming** — Extracts the dominant color from the active cover art or artist photo (WCAG-clamped to `≥ 4.5:1` contrast against white text) for subtle header and fullscreen ambient washes, while keeping progress bars strictly on the Blody crimson palette.
- **Live Debounced Search (`300 ms`)** — Auto-focuses on open (`Ctrl+L` / `/`), includes an inline `×` clear button, saves your last **8 recent searches** locally, preserves previous results while loading new queries, discards stale out-of-order responses, deduplicates identical songs, and highlights matching artist profiles with a high-contrast CTA.
- **Liked Songs, Recientes, Albums & Playlists** — Compact Spotify-style track tables with a live **3-bar animated equalizer indicator** on the active track (freezes cleanly on pause), hover-revealed `⋯` / right-click context menu (**Play Next**, **Add to Queue**, **Add to Playlist**, **Go to Album**, **Go to Artist**, **Like**), auto-dismissing feedback toasts, centered empty states with direct actions, automatic cross-ID song deduplication, 2×2 cover mosaics in **Mis listas**, and a top-left `← Volver` button across detail views.
- **Visible Priority Queue & Gapless Preloading** — Spring-animated slide-in right-side queue panel (`Q`) with separate reorderable **A continuación** (priority queue) and context list sections (`↑` / `↓`, remove, clear, jump-to-track, `Prev` history recall) plus background preloading of the next track's manifest and first segment.
- **GPU Micro-Animations & Idle Efficiency** — Smooth RGB crossfade theming across tracks, artists, albums, playlists, and categories; hover-expanding progress/volume sliders (`3 → 5 pt`) with square thumb reveal and **mouse-wheel volume (±5%)**; periodic animation timer pauses automatically when idle (`~1%` settled idle CPU on Linux XWayland).
- **Session Restore & 200 MB On-Disk Cover Cache** — Persists your library, search history, EQ profile, volume, mute/shuffle/repeat flags, context queue, priority `up_next` queue, active track, playback position, and **last open view** in `~/.local/share/blody/library.json` (Linux) or `%APPDATA%\blody\library.json` (Windows), restoring paused on reopen. Caches covers on disk under `~/.cache/blody/covers/` (Linux) or `%LOCALAPPDATA%\blody\cache\covers\` (Windows) with automatic oldest-first eviction capped at `200 MB`.
- **Unique 2×2 Playlist Mosaics** — **Mis listas** automatically renders a 2×2 mosaic from the first 4 distinct album covers in each playlist (falling back to a single cover when fewer than 4 unique covers exist, or a minimal placeholder when empty).
- **Mood Categories in Search & Artist Profiles** — Opening **Búsqueda** displays 2-column mood/genre cards with tilted album artwork (`Ejercicio`, `Calma`, `Dormir`, `Fiesta`, `Gaming`, `Romance`, `Concentración`, `Tristeza`, `Viaje`, `Éxitos`). Explore shows the most-listened albums globally (Apple Music Most Played RSS bridged to YouTube Music tracklists). Artist pages render progressively with album-grouped songs and live progress feedback.
- **Real-Time 8-Band Equalizer** — Dedicated **Ecualizador** tab (`E` / `Ctrl + 5`) with lock-free stereo RBJ biquad filtering (`60 Hz`, `150 Hz`, `400 Hz`, `1 kHz`, `2.5 kHz`, `6 kHz`, `12 kHz`, `16 kHz`), soft-clip guard, 6 quick presets (`Plano`, `Graves+`, `Voces`, `Electrónica`, `Rock`, `Noche`), compact circular **Graves / Medios / Agudos** rotary knobs, 8 straight-edge square frequency sliders, and clear reset controls (`Restablecer todo (0 dB)` / `0 dB`).
- **HLS AAC-LC Audio & Multi-Client Fallback** — Streams audio-only YouTube Music HLS **AAC-LC (`128–256 kbps`, `44.1 kHz`)** decoded natively via embedded `uaac.h` over `miniaudio` (skipping non-ADTS spatial `itag 293/294`), with automatic fallback across InnerTube clients (`VISIONOS` → `IOS` → `ANDROID_VR`), studio-version duration matching, and a visible dismissible error banner when a track cannot be played.
- **Fullscreen Player, Dimmed Lyrics & Blody Mini** — Snappy non-overlapping transition (`P`) into a large centered cover player with `Prev` / `Play` / `Next` grouped together, synchronized LRCLIB lyrics (`L`) with dimmed inactive lines and top/bottom header fades, and a compact **Blody Mini** window with a flush `2px` clickable progress bar.
- **System Media Keys** — **MPRIS2** over D-Bus on Linux (`org.mpris.MediaPlayer2.blody`, loaded dynamically via `libdbus-1.so.3` with interpolated position, `Seeked` signals, `Introspect`, and cached local cover art) and **Windows SMTC** (title/artist/album/thumbnail URI, timeline seek properties, `PlaybackPositionChangeRequested`, and hardware media keys via `WM_HOTKEY`).

## Architecture

| Package | Purpose |
| :--- | :--- |
| [`ytmusic/`](ytmusic/) | Native Blood YouTube Music InnerTube client (`http` + `tls.awslc` + `std.json`) for debounced search, global Explore, album tracklists, artist profiles, LRCLIB lyrics, and multi-client HLS AAC-LC stream resolution. |
| [`sound/`](sound/) | Cross-platform audio engine over [`miniaudio`](https://github.com/mackron/miniaudio) (PipeWire/PulseAudio/ALSA on Linux, WASAPI on Windows), lock-free 8-band RBJ biquad EQ (`blody_sound.c`), active embedded **AAC-LC** decoder (`uaac.h` / `blody_aac.c`), plus vendored C99 `libopus` and pure-Blood WebM/EBML demuxer (`webm.blood`). |
| [`app/blody/`](app/blody/) | GPU-accelerated native desktop UI (`pkg/ui`: Vulkan + `wgpu-native` v29 on Linux, Direct3D 12 + Win32 on Windows), MVU state, background worker channels, MPRIS2/SMTC (`blody_media.c`), window controls (`blody_window.c`), disk cover cache (`covers.blood`), dynamic cover color extraction (`theme.blood`), and JSON persistence (`library.blood`). |

## Keyboard Shortcuts

| Key | Action |
| :--- | :--- |
| `Space` | Play / Pause *(outside text input pages)* |
| `Left` / `Right` | Seek `-5s` / `+5s` |
| `Ctrl + Left` / `Ctrl + Right` | Previous / Next track |
| `Ctrl + Up` / `Ctrl + Down` | Volume Up / Down |
| `M` | Mute / Unmute |
| `S` / `R` | Toggle Shuffle / Repeat |
| `Q` | Toggle Queue Panel (`A continuación`) |
| `Right-click` / `⋯` | Quick Actions Menu (Queue, Playlist, Album, Artist, Like) |
| `Scroll` *(on volume)* | Adjust Volume `±5%` |
| `Ctrl + L` or `/` | Open Search |
| `Ctrl + 1` / `2` / `3` / `4` | Search / Liked Songs / Explore / Playlists |
| `Ctrl + 6` | Recent Tracks (`Recientes`) |
| `E` or `Ctrl + 5` | 8-Band Equalizer (`Ecualizador`) |
| `P` | Toggle Fullscreen Player |
| `L` | Toggle Real-Time Lyrics *(in Fullscreen Player)* |
| `?` / `Esc` | Open / Close Shortcuts Overlay or Fullscreen Player |

## Build from Source

Requires **Blood `0.0.28`** ([blood-lang.org](https://blood-lang.org/)). No external media players or CLI tools are required at runtime.

### Linux (`x86_64`)

Install development packages for Wayland, XCB, xkbcommon, FreeType, HarfBuzz, Fontconfig, Vulkan, ALSA, and `clang`/`lld`, plus **`wgpu-native` v29.0.1.1** into `/usr/local` (required on Linux for the Vulkan/Wayland GPU renderer; pre-bundled inside the AppImage):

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

`install-linux.sh` installs the binary to `~/.local/bin/blody`, copies the Blody logo icons (`128×128`, `256×256`, `512×512`) into `~/.local/share/icons/hicolor/`, and installs `~/.local/share/applications/blody.desktop` (`StartupWMClass=blody`).

### Windows (`x86_64`)

On Windows, `pkg/ui` uses native **Direct3D 12** (no `wgpu-native` dependency required) and `app/blody/blody.ico` (16–256 px) is embedded automatically via `app/blody/package.blood`.

Prerequisites: **LLVM (`clang.exe` / `lld-link.exe`)**, **Visual Studio Build Tools (MSVC + Windows SDK)**, and **Blood `0.0.28`**:

```powershell
# Install Blood 0.0.28
Invoke-WebRequest -Uri "https://raw.githubusercontent.com/anomalyco/blood/HEAD/tools/install/install.ps1" -OutFile install.ps1
pwsh -File install.ps1 -Version 0.0.28

# Verify and build release executable
blood check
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
| ![#17171C](https://img.shields.io/badge/-%20-17171C?style=flat-square) | **Surface** | `#17171C` | Cards, inputs & player bar |
| ![#D8D2C8](https://img.shields.io/badge/-%20-D8D2C8?style=flat-square) | **Warm Bone** | `#D8D2C8` | Primary buttons & wordmark |
| ![#A8242E](https://img.shields.io/badge/-%20-A8242E?style=flat-square) | **Blody Crimson** | `#A8242E` | Active nav bar, progress bar & EQ accent |

## License

Licensed under the [MIT License](LICENSE).

---

<div align="center">

<sub>Inspired by <a href="https://github.com/awesamarth/bloodify">Bloodify</a> · Built with <a href="https://blood-lang.org/">Blood</a></sub>

</div>
