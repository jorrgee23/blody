# Blody

An ultra-lightweight, Spotify-style desktop music player for **Linux** and **Windows**, written in the **[Blood](https://blood-lang.org/)** programming language and powered by the **YouTube Music InnerTube API** (no subscription required).

Inspired by [Bloodify](https://github.com/awesamarth/bloodify) (macOS-only) and [Mochy Music](https://github.com/realidkroo/Mochy-Music) / [InnerTubeX](https://github.com/MetrolistGroup/innertubex).

## Architecture

- **`ytmusic/`** — 100% native Blood YouTube Music InnerTube client (`http` + `tls.awslc` + `std.json`). Uses `WEB_REMIX` for song/album search and `ANDROID_VR` / `VISIONOS` with `visitor_id` for direct unauthenticated audio stream resolution.
- **`sound/`** — Cross-platform audio engine in Blood + minimal C FFI over [`miniaudio`](https://github.com/mackron/miniaudio) (PipeWire/PulseAudio/ALSA on Linux, WASAPI on Windows), built-in single-header AAC-LC decoder (`sound/c/uaac.h` for HLS streaming with full 0%–100% seeking), plus a pure-Blood WebM/EBML demuxer (`sound/webm.blood`) and vendored portable C99 [`libopus`](https://opus-codec.org/) decoder. **Zero external runtime dependencies (`ffmpeg` / `yt-dlp` not required).**
- **`app/blody/`** — Native GPU-accelerated Spotify-style desktop UI built on Blood's `pkg/ui` (Vulkan + Wayland/XCB on Linux, Direct3D 12 + Win32 on Windows), with local persistent library (`Liked Songs`, `Recently Played`, `Playlists`, `Albums`) stored in `~/.local/share/blody/library.json` (Linux) or `%APPDATA%\blody\library.json` (Windows).

## Current Features (v0.1)

- Search songs and albums on YouTube Music natively (no login or subscription needed)
- Play / Pause / Next / Previous / Volume controls with real audio playback
- Liked Songs, Recently Played, and custom Playlists persisted locally
- ~6 MB native release binary on Linux
- Automated GitHub Actions CI for Linux (`x86_64`) and Windows (`x86_64`)

## Build & Run

Requires **Blood `0.0.28`** ([blood-lang.org](https://blood-lang.org/)). No external media players or CLI tools (`ffmpeg`, `yt-dlp`) are required at runtime on Linux or Windows.

On Linux, install `wgpu-native` v29 into `/usr/local` for the Vulkan/Wayland GPU renderer, then run `./scripts/build-linux.sh`.

```sh
# Check and run unit tests
blood check
blood test

# Build release binary
blood build --release blody.main -o out/blody
./out/blody

# Test YouTube Music InnerTube search & stream resolution from CLI
blood run blody.probe.main -- "Daft Punk Instant Crush"
```

## Roadmap

- [x] Blood `0.0.28` workspace + Linux/Windows CI
- [x] Native Blood YouTube Music InnerTube search & stream resolver
- [x] Cross-platform `miniaudio` speaker FFI
- [x] Spotify-style native UI (Home, Search, Liked Songs, Albums, Playlists, Player bar)
- [ ] Album cover art loading & disk caching (`image` package)
- [ ] Full album view (`browse` endpoint) & artist pages
- [x] Native Opus/WebM streaming demuxer & built-in `libopus` decoder (zero `ffmpeg` dependency)
- [ ] 10-band equalizer (ported from Bloodify), seek bar, keyboard shortcuts, and media keys (MPRIS / SMTC)
- [ ] Synchronized lyrics & visualizer
