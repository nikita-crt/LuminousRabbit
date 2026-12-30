<div align="center">

<img src="docs/assets/luminous-rabbit.png" alt="Luminous Rabbit logo" width="160">

# Luminous Rabbit

Bring your legal PC copy of **Yosuga no Sora** (KiriKiri 2 `.xp3`) to **PSP**, **PPSSPP**, **Windows**, and **Linux**.

![Platform](https://img.shields.io/badge/platform-PSP%20%7C%20PPSSPP%20%7C%20Windows%20%7C%20Linux-informational)
![Engine](https://img.shields.io/badge/engine-C%2B%2B17%20%2F%20SDL2-00599C)
![Version](https://img.shields.io/badge/version-v1.9.34-blue)
![Assets](https://img.shields.io/badge/game%20files-not%20included-green)
![License: MIT](https://img.shields.io/badge/license-MIT-green)

</div>

> [!CAUTION]
> **18+ / NSFW & Sensitive Content Warning**
>
> *Yosuga no Sora* is an adult visual novel (**18+ / NSFW**) containing sexually explicit scenes and **sensitive themes** (including incestuous relationships, grief/loss, and mature dramatic situations).
>
**Supported PC version:** *Yosuga no Sora* — PC Windows edition with KiriKiri 2 (`.xp3`) archives (English fan-translation / original JP).

> This repository contains **ZERO copyrighted, NSFW, or explicit game content** — only original MIT-licensed engine code, conversion tools, open-source fonts, documentation, and original branding. You must supply your own legally obtained PC copy to build and run it.

---

## Screenshots

<p align="center">
  <img src="docs/screenshots/home-sora-summer.png" width="48%" alt="Home — Sora Summer">
  <img src="docs/screenshots/home-twilight-haruka.png" width="48%" alt="Home — Twilight Haruka">
</p>
<p align="center">
  <img src="docs/screenshots/gameplay-twilight.png" width="48%" alt="Gameplay — Twilight Haruka">
  <img src="docs/screenshots/save-slots.png" width="48%" alt="36 save slots">
</p>
<p align="center">
  <img src="docs/screenshots/music-player.png" width="48%" alt="Music & SFX Player">
  <img src="docs/screenshots/gallery-icons.png" width="48%" alt="Digital Museum">
</p>

---

## Features & Specs

- **306 story scenarios** compiled from `data.xp3` + `patch.xp3` → `scripts/*.lrvn` (`39,292` lines)
- **339 backgrounds & CGs** (`480×272`) + **883 sprites** (TLG6 decoded via pure C `tlg2png.c`)
- **19 BGM & 115 SFX** + **17,555 voice lines** packed in `voice.pak` (`LRPK v1`)
- **Themes:** *Sora Summer* & *Twilight Haruka* · **PC Original** frosted sky-blue text box
- **36 save slots** with thumbnails, backlog w/ voice replay, auto/skip/rollback, flowchart, Digital Museum & WAV export

- **Converter:** Pure Python + `tlg2png.c` (bundled `ffmpeg` for optional opening movies)
- **Right-aligned XMB art:** `PIC1.PNG` (`480×272`) keeps the left side clear so the PSP XMB game icon never covers the title or logo.

## Quick Setup

Download the latest release from **[GitHub Releases](https://github.com/nikita-crt/LuminousRabbit/releases/latest)**:

- **Windows:** extract `LuminousRabbit-Windows-and-PSP.zip` and run **`LuminousRabbitSetup.exe`** (includes PC player + `EBOOT.PBP`).
- **Linux:** download **`LuminousRabbitSetup-x86_64.AppImage`**, run `chmod +x LuminousRabbitSetup-x86_64.AppImage`, and launch it (bundles **`EBOOT.PBP`** inside!).
- **Update existing PSP install in one click:** use **[Luminous Hub](https://github.com/nikita-crt/LuminousHub/releases/latest)**.

### CLI Conversion

```bash
python3 tools/build_psp_data.py --game-dir "/path/to/Yosuga no Sora" --work work --include-voices
```

---

## Luminous Series

| Project | Target | Themes | Latest |
| --- | --- | --- | --- |
| **[Luminous Rabbit](https://github.com/nikita-crt/LuminousRabbit)** | *Yosuga no Sora* (KiriKiri 2) | Sora Summer / Twilight Haruka | `v1.9.25` |
| **[Luminous Rabbits](https://github.com/nikita-crt/LuminousRabbits)** | *Haruka na Sora* (Entis GLS) | Sora Summer / Twilight Haruka | `v0.1.21` |
| **[Luminous Song](https://github.com/nikita-crt/LuminousSong)** | *Saya no Uta* (Nitroplus NPA) | Crimson Song / Saya Mist | `v0.1.21` |
| **[Luminous Milk](https://github.com/nikita-crt/LuminousMilk)** | *Milk inside a bag of milk* (Ren'Py) | Milk Void / Milk Static | `v0.1.17` |
| **[Luminous Prohibited](https://github.com/nikita-crt/LuminousProhibited)** | *euphoria* (YU-RIS v474) | Prohibited Slate / Clinical White | `v0.1.20` |
| **[Luminous Black](https://github.com/nikita-crt/LuminousBlack)** | *Bible Black* (ActiveSoft A98) | Obsidian Gold / Crimson Ritual | `v0.1.22` |
| **[Luminous Agape](https://github.com/nikita-crt/LuminousAgape)** | *Maggot Baits* (YU-RIS v481) | Agape Amber / Amber Parchment | `v0.1.21` |
| **[Luminous Dead](https://github.com/nikita-crt/LuminousDead)** | *Dead Days* (YU-RIS v500) | Dead Ash / Overcast Mist | `v0.1.21` |
| **[You Me and Luminous](https://github.com/nikita-crt/YouMeAndLuminous)** | *You and Me and Her* (Nitroplus NPK3) | Miyuki Rose / Sakura Daylight | `v0.3.7` |
| **[Luminous Muramasa](https://github.com/nikita-crt/LuminousMuramasa)** | *Full Metal Daemon Muramasa* (Nitroplus NPK3) | Forged Crimson / Ivory Washi | `v0.1.22` |
| **[Luminous Clown](https://github.com/nikita-crt/LuminousClown)** | *Gore Screaming Show* (Black Cyc GPK/SPT) | Carnival Crimson / Porcelain Big-Top | `v0.1.21` |
| **[Luminous Hub](https://github.com/nikita-crt/LuminousHub)** | All-in-one PSP `EBOOT.PBP` Updater | Detects PSP, update status & self-update | `v0.1.23` |

---

## License & Credits

MIT License (`LICENSE`). *Yosuga no Sora* is © Sphere / CUFFS. MIT-licensed fan engine/preservation project.
