<div align="center">

<img src="docs/assets/luminous-rabbit.png" alt="Luminous Rabbit provisional logo" width="240">

# Luminous Rabbit

**Yosuga no Sora** (PC · Sphere · KiriKiri 2), ported as a native homebrew engine & launcher for **PlayStation Portable (PSP / PPSSPP)**.<br>
Includes a **Digital Museum** in the style of [Ocean Crab](https://github.com/santiagoarce-rgb/OceanCrab), built strictly from the player's own PC copy.

![Platform](https://img.shields.io/badge/platform-PSP%20%7C%20PPSSPP-informational)
![Language](https://img.shields.io/badge/engine-C%20%2F%20C%2B%2B%20%28pspdev%29-00599C)
![Assets](https://img.shields.io/badge/game%20files-not%20included-green)
![License: MIT](https://img.shields.io/badge/license-MIT-green)

</div>

> [!CAUTION]
> **18+ / NSFW & Sensitive Content Warning**
>
> *Yosuga no Sora* is an adult visual novel (**18+ / NSFW**) that contains sexually explicit scenes and **sensitive themes** (including incestuous relationships, grief/loss, and mature dramatic situations).
>
> **This repository contains ZERO copyrighted, NSFW, or explicit game content** — only original engine code, asset conversion tools, documentation, and the provisional Luminous Rabbit logo. You must supply your own legally obtained PC copy to build and run it.

## Overview

*Yosuga no Sora* was released on Windows using the **KiriKiri 2 (TVP / KAG)** engine. Because no official PSP version exists, **Luminous Rabbit** provides:

1. **Asset converter (`tools/`)** — Python tools that read the player's local `.xp3` archives (applying the game's own extraction filter), decode `.tlg` images, resize backgrounds and sprites for the PSP's `480×272` screen, re-encode audio for Memory Stick limits, and compile `.ks` KAG scripts into a compact runtime format.
2. **PSP Launcher & Engine (`src/`)** — A native `EBOOT.PBP` built with `pspdev` featuring:
   - **Launcher** inspired by Ocean Crab's style (Play, Museum, Settings, status of converted data).
   - **Digital Museum** (History, Music & Sound test, Gallery index, Script/Tech notes, Unused/Stats — populated locally from the user's own disc/files).
   - **Visual Novel Runtime** (in progress): script VM, backgrounds, character layers, transitions, backlog, save/load, music, SFX, and voices.

## Storage Layout (Recommended)

Because the PC game archives total `~1.8 GB` and extracted/converted files require additional space:

- **Source repository** (small, code only): this repo
- **PSP SDK (`pspdev`)**: `/mnt/BIG_GAMES/pspdev`
- **Extracted / converted assets**: `/mnt/BIG_GAMES/YosugaNoSoraPSP-work`

Never place `.xp3` archives, extracted assets, scripts, images, audio, or `EBOOT.PBP` builds inside git history.

## Building (PSP)

Prerequisites: `pspdev` (with `psp-gcc`, `psp-g++`, `cmake`, `mksfoex`, `pack-pbp`).

```bash
export PSPDEV=/mnt/BIG_GAMES/pspdev
export PATH="$PSPDEV/bin:$PATH"

psp-cmake -S . -B build -G Ninja
cmake --build build
```

Run headless or interactively with PPSSPP (`PPSSPPHeadless` / `PPSSPPQt`) or copy `build/EBOOT.PBP` to `PSP/GAME/LuminousRabbit/` on a real PSP.

## Roadmap

- [x] Inspect PC KiriKiri 2 `.xp3` archives and plugin requirements
- [x] Install `pspdev` toolchain on external HDD
- [x] Initialize public `LuminousRabbit` repository (with 18+ / NSFW notice, zero game files)
- [ ] First booting `EBOOT.PBP` launcher with provisional logo & Museum shell (PSP `480×272`)
- [ ] XP3 extractor + TLG5/TLG6 decoder + patch override loader (`data.xp3` + `patch.xp3`)
- [ ] KAG script compiler & minimal VN runtime (backgrounds, sprites, text box, choices, saves)
- [ ] Audio playback (BGM, SFX, voices) & video playback
- [ ] Digital Museum rooms reading locally converted archives
- [ ] Replace provisional logo with the author's hand-drawn artwork

## Credits

- Launcher & Digital Museum design inspired by **[Ocean Crab](https://github.com/santiagoarce-rgb/OceanCrab)**, **[Cyborg Kitty](https://github.com/santiagoarce-rgb/CyborgKitty)**, **[Spooky Cerberus](https://github.com/santiagoarce-rgb/SpookyCerberus)**, and **[Gay Unicorn](https://github.com/santiagoarce-rgb/GayUnicorn)**.
- Built with the open-source **[pspdev](https://github.com/pspdev/pspdev)** SDK.

*Yosuga no Sora* is © Sphere / CUFFS. This is a non-commercial fan engine/preservation project, not affiliated with or endorsed by them.
