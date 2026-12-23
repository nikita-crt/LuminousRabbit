<div align="center">

<img src="docs/assets/luminous-rabbit.png" alt="Luminous Rabbit logo" width="220">

# Luminous Rabbit

**Yosuga no Sora** (PC · Sphere · KiriKiri 2), ported as a native homebrew engine & launcher for **PlayStation Portable (PSP / PPSSPP)** and Linux PC.<br>
Includes a **Digital Museum** in the style of [Ocean Crab](https://github.com/nikita-crt/OceanCrab), built strictly from the player's own PC copy.

![Platform](https://img.shields.io/badge/platform-PSP%20%7C%20PPSSPP%20%7C%20Linux-informational)
![Language](https://img.shields.io/badge/engine-C%20%2F%20C%2B%2B%20%28pspdev%29-00599C)
![Version](https://img.shields.io/badge/version-v1.0.0-blue)
![Assets](https://img.shields.io/badge/game%20files-not%20included-green)
![License: MIT](https://img.shields.io/badge/license-MIT-green)

</div>

> [!CAUTION]
> **18+ / NSFW & Sensitive Content Warning**
>
> *Yosuga no Sora* is an adult visual novel (**18+ / NSFW**) that contains sexually explicit scenes and **sensitive themes** (including incestuous relationships, grief/loss, and mature dramatic situations).
>
> **This repository contains ZERO copyrighted, NSFW, or explicit game content** — only original engine code, asset conversion tools, documentation, open-source embedded fonts, and the original Luminous Rabbit logo. You must supply your own legally obtained PC copy to build and run it.

## Screenshots

*(Safe-for-work engine previews showing the launcher, Digital Museum, and visual novel runtime running a local copy — zero game files are included in this repository.)*

<p align="center">
  <img src="docs/screenshots/home-sora-summer.png" width="48%" alt="Luminous Rabbit Home — Sora Summer theme">
  <img src="docs/screenshots/home-twilight-haruka.png" width="48%" alt="Luminous Rabbit Home — Twilight Haruka theme">
</p>
<p align="center">
  <img src="docs/screenshots/gameplay-twilight.png" width="48%" alt="In-game dialogue preview — Twilight Haruka theme">
  <img src="docs/screenshots/save-slots.png" width="48%" alt="36-slot save & load menu">
</p>
<p align="center">
  <img src="docs/screenshots/music-player.png" width="48%" alt="Music & SFX — 2000s Summer Piano Player">
  <img src="docs/screenshots/gallery-icons.png" width="48%" alt="Digital Museum UI with real PlayStation button icons">
</p>

## Overview

*Yosuga no Sora* was released on Windows using the **KiriKiri 2 (TVP / KAG)** engine. Because no official PSP version exists, **Luminous Rabbit** provides:

1. **Asset converter (`tools/`)** — Python & pure-C tools (`tlg2png.c`, `xp3_extract.py`, `kag_compile.py`, `build_psp_data.py`, `convert_movies.py`) that read your local `.xp3` archives, decode **TLG6** images with true colors & alpha, resize backgrounds (`480×272`) and sprites (`height=272`), compile all **306 `.ks` scenarios** into compact **`LRVN v1`** bytecode, and optionally extract all **17,555 voice lines** and **opening movies**.
2. **Native PSP / PC Engine & Launcher (`src/`)** — Built with `pspdev` + `SDL2` (`SDL2_ttf`, `SDL2_image`, `SDL2_mixer`):
   - **Soft late-2000s anime VN / lolita summer UI** with 4 embedded open-source fonts (`Open Sans`, `Vera Serif`, `Open Sans Light`, `Open Sans Italic`) and two themes (**`Sora Summer`** & **`Twilight Haruka`**).
   - **Full Visual Novel Runtime**: crossfades, sprite fade-ins, `@Move` / `@Leave` / `@MoveCamera` / `@Flash` / `@Tone`, real `@if` / `@elsif` / `@else` branching, `@AddSelect` choices, persistent global flags, BGM, SFX, ambient loops (`@PlayEnvSe`), and full **voice acting**.
   - **Modern VN Features (`v1.0.0`)**:
     - **36 Save Slots** (6 pages × 6) with **BG thumbnails**, timestamps, and playtime
     - **Quick Save / Quick Load**, **Auto Mode**, **Skip Mode** (`Skip Read Only`), and **32-step Rollback**
     - **Interactive Backlog** (jump back to snapshot or replay voice)
     - **Independent Volume Mixer** (`Master`, `BGM`, `SFX`, `Voice`)
     - **Route Flowchart** (`Common → Sora / Nao / Akira / Kazuha / Motoka → Epilogue`) highlighting visited scenes
     - **Text Box Customization** (opacity `25–100%`, 7 colors, 3 sizes, 4 fonts, character text tinting, typewriter & effects speed)
     - **Remappable Controls** (`Western X/O` ↔ `Japan O/X` preset)
     - **Playtime & `% Read` tracking**, **unlockable CG Gallery** (`All / Unlocked`), and **subtle Quick-Action Strip**
     - **Settings directly from Pause Menu**
   - **Digital Museum**: `History` (with **Movie Player**), `Music & SFX` (**2000s Summer Piano Player**), `Gallery` (`BG/CG` & `Sprites` fullscreen viewer), `Scripts`, `Stats`, and `Collection` (for your own box/manual scans).

## How to Play (Bring Your Own Copy)

Because this repo contains **no game files**, anyone who owns a legal PC copy of *Yosuga no Sora* can play it in **3 steps**:

### Easiest Way on Windows (GUI — no terminal needed!)

1. Download **`LuminousRabbit-Windows-and-PSP.zip`** from the latest GitHub Release / Actions artifact and extract it.
2. Double-click **`LuminousRabbitSetup.exe`**.
3. Pick your legal *Yosuga no Sora* PC folder, pick an output folder (e.g., `E:\PSP\GAME\LuminousRabbit\` or a folder on your Desktop), choose whether to include **Voices (~944 MB)** and **Opening Movies (~29 MB)**, and click **`Convert & Prepare`**.
4. When done, click **`Play on PC`** (runs native `LuminousRabbit.exe`!) or **`Open Folder`** to copy `EBOOT.PBP` + `data/` to your PSP / PPSSPP.

### Manual Way (Linux / CLI)
Requirements: `python3`, `pillow`, `gcc`, and `ffmpeg` (optional, only for movies).

```bash
# 1) Compile the TLG6 image decoder
mkdir -p work/bin
gcc -O2 -Wall tools/tlg2png.c -lpng -lz -o work/bin/tlg2png

# 2) Extract scripts & compile all 306 scenarios into compact LRVN bytecode
python3 tools/xp3_extract.py --xp3 "/path/to/Yosuga no Sora/data.xp3"  --out work/data
python3 tools/xp3_extract.py --xp3 "/path/to/Yosuga no Sora/patch.xp3" --out work/patch
python3 tools/kag_compile.py --work work

# 3) Build PSP-ready data/ (~180 MB base, +944 MB with --include-voices)
python3 tools/build_psp_data.py \
  --game-dir "/path/to/Yosuga no Sora" \
  --work work \
  --include-voices

# 4) (Optional) Convert opening movies for Museum -> History
python3 tools/convert_movies.py \
  --game-dir "/path/to/Yosuga no Sora" \
  --out work/psp_data/movies \
  --fps 15
```

### 2. Copy to PSP / PPSSPP (or run on Linux PC)

- **Real PSP**: copy `EBOOT.PBP` to `ms0:/PSP/GAME/LuminousRabbit/EBOOT.PBP` and copy `work/psp_data/` as `ms0:/PSP/GAME/LuminousRabbit/data/`.
- **PPSSPP (PC / Android / Steam Deck)**: put `EBOOT.PBP` and `data/` inside the same folder (`.../PSP/GAME/LuminousRabbit/`) and open `EBOOT.PBP`.
- **Native Linux PC build**: compile `src/*.cpp` with `g++ -std=c++17` + `sdl2 SDL2_ttf SDL2_image SDL2_mixer` and run the binary from a directory containing `psp_data/` (or `data/`).

### 3. Controls (defaults — remappable in `Settings → Controls`)

| Action | PSP | PC Keyboard |
| --- | --- | --- |
| Advance / Confirm | `Cross (X)` | `Enter` / `Z` |
| Pause / Back | `Circle (O)` | `Esc` / `X` |
| Hide Text Box | `Triangle` | `H` |
| Backlog (Log) | `Square` | `S` |
| Auto Mode / Flowchart (Museum) | `START` | `Space` |
| Quick Save | `SELECT` | `Tab` / `Backspace` |
| Rollback | `D-Pad Left` | `←` |
| Skip Mode | `D-Pad Right` | `→` |
| Replay Voice | `D-Pad Up` | `↑` |
| Prev / Next Scene (or Save Page) | `L` / `R` | `Q` / `E` |

## Storage Layout (Recommended)

Because the PC game archives total `~1.8 GB` and extracted/converted files require additional space:

- **Source repository** (small, code only): this repo
- **PSP SDK (`pspdev`)**: `/mnt/BIG_GAMES/pspdev`
- **Extracted / converted assets**: `/mnt/BIG_GAMES/YosugaNoSoraPSP-work`

Never place `.xp3` archives, extracted assets, scripts, images, audio, movies, screenshots, or `EBOOT.PBP` builds inside git history.

## Building from Source (PSP)

Prerequisites: `pspdev` (with `psp-gcc`, `psp-g++`, `cmake`, `mksfoex`, `pack-pbp`).

```bash
export PSPDEV=/mnt/BIG_GAMES/pspdev
export PATH="$PSPDEV/bin:$PATH"

psp-cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## Roadmap

- [x] Inspect PC KiriKiri 2 `.xp3` archives and plugin requirements
- [x] Install `pspdev` toolchain on external HDD
- [x] Initialize public `LuminousRabbit` repository (with 18+ / NSFW notice, zero game files)
- [x] Booting `EBOOT.PBP` launcher with provisional logo & live Digital Museum (`480×272`)
- [x] XP3 extractor + pixel-accurate TLG6 decoder + patch override loader (`data.xp3` + `patch.xp3`)
- [x] KAG script compiler & full VN runtime (backgrounds, sprites, transitions, branching, choices, 36 saves w/ thumbnails)
- [x] Audio playback (BGM, SFX, ambient loops, **all 17,555 voice lines**) & opening movie player
- [x] Soft late-2000s anime VN UI (`SDL2_ttf`), 2 themes, original config options, remappable controls & 13 modern VN features
- [x] Replace provisional logo with the author's hand-drawn artwork
- [x] Publish `v1.0.0` release on GitHub (`EBOOT.PBP` + Windows GUI bundle, zero game assets)

## Credits

- Launcher & Digital Museum design inspired by **[Ocean Crab](https://github.com/nikita-crt/OceanCrab)**, **[Cyborg Kitty](https://github.com/nikita-crt/CyborgKitty)**, **[Spooky Cerberus](https://github.com/nikita-crt/SpookyCerberus)**, and **[Gay Unicorn](https://github.com/nikita-crt/GayUnicorn)**.
- Built with the open-source **[pspdev](https://github.com/pspdev/pspdev)** SDK, `SDL2`, `SDL2_ttf`, `SDL2_image`, and `SDL2_mixer`.
- Bundled UI fonts: Open Sans (SIL OFL) & Bitstream Vera Serif (permissive).

*Yosuga no Sora* is © Sphere / CUFFS. This is a non-commercial fan engine/preservation project, not affiliated with or endorsed by them.
