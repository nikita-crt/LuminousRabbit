## v1.9.34

- **Fixed hidden `Screen Mode` option in Text Box & Audio Settings (`src/main.cpp`):** bumped `kTotalRows` from `22` to `23` to match `kBoxRows = 23` so row 22 (`Screen Mode: Original 4:3 / Cropped (Fill) / Stretched`) is now visible and selectable in the menu.
- No script rebuild required — just update **`EBOOT.PBP`** (via Luminous Hub or GitHub Releases).

---

## v1.9.33

- **Camera `ActionWave` screen shakes (`tools/kag_compile.py`):** compiles all 150 `@action id=カメラ action=ActionWave` camera waves into real `OP_SHAKE = 32` instructions with authentic amplitude and `cycle * count` duration (comma-safe attribute parsing).
- **Expanded transition rules & em-dash typography (`src/vn_vm.cpp`, `src/vn_engine.cpp`):** added `wip_mozlr`, `slide_l/r/t/b`, `slide_cg_l`, and `cloud_a` wipe mappings in `OP_UPDATE`, and preserved `U+2014`/`U+2015` (`—`) as true UTF-8 em-dashes in `to_ascii_safe()`.
- **Converter sprite width cap (`tools/build_psp_data.py`):** `resize_char()` now scales by `min(272/h, 480/w)` to prevent wide sprites from exceeding PSP GU texture limits.
- **Upgrade tip:** Update **`EBOOT.PBP`** and optionally run **Rebuild Scripts** in Luminous Hub (`v0.2.5+`) to enable all 150 camera shakes!

---

## v1.9.32

- **Deferred FX clocks & responsive transitions (`src/vn_engine.cpp`, `src/vn_vm.cpp`, `src/vn_render.cpp`):** defers `bg_fade`, `flash`, `camera`, `zoom`, `shake`, `char_fade`, `move_char`, and `trans_start` until the first rendered frame (`-1.f`/`-2.f`) so Memory Stick I/O never eats animations; pauses typewriter/Auto Mode during active transitions and lets Confirm (`X`) finish transitions immediately without skipping unread dialogue. Also wired decaying `OP_SHAKE` camera offset into `vn_render.cpp`.
- **80% fewer textbox draw calls (`src/vn_render.cpp`):** replaced the 74–110 per-row `Original` gradient loop with crisp 7 px rounded top rows + 10 smooth vertical bands (17 draw calls, 0 extra VRAM).
- **`SoftText` VRAM halving & `wrap_px` LRU cache (`src/soft_ui.hpp`, `src/soft_ui.cpp`):** renders pure-white glyph textures once and tints via hardware `SDL_SetTextureColorMod`/`AlphaMod` (cuts outlined/shadowed dialogue VRAM in half and stops fading alpha from thrashing cache), lowers PSP glyph cap to `48`, and caches the last 16 `wrap_px()` layouts to eliminate per-frame `TTF_SizeUTF8()` storms on 333 MHz MIPS.
- **Reduced Memory Stick FAT32 wear (`src/vn_vm.cpp`, `src/vn_render.cpp`):** raised periodic autosave interval from every `10` to every `25` lines (scenario transitions, choices, and pause/exit still save immediately).
- No script rebuild required — just update **`EBOOT.PBP`** (via Luminous Hub or GitHub Releases).
- Synced `kVersion` and `APP_VERSION` to **`1.9.32`**.

---

## v1.9.31

- **Instant memory-only Save/Load replay (`src/vn_engine.hpp`, `src/vn_engine.cpp`):** rewritten `load_state_file()` replays `0..saved.pc` purely in RAM (zero intermediate `IMG_Load()` / `Mix_LoadMUS()` / `Mix_LoadWAV()` Memory Stick reads), committing only the final visible BG, sprites, BGM, env SE, tone, camera, zoom, and CRT state.
- **Choice-branch & scene-cut fidelity on load:** saves and restores `C <last_select>` (100% backward-compatible with older saves), restores `flags_` + `last_select_` before replay so `OP_IF`/`OP_JUMP` follow the played branch, and clears sprites on `OP_BLACKOUT` and location changes (`bXX` -> `bYY`) so zero ghost characters appear after loading.
- No script rebuild required — just update **`EBOOT.PBP`** (via Luminous Hub or GitHub Releases).
- Synced `kVersion` and `APP_VERSION` to **`1.9.31`**.

---

## v1.9.30

- **Implemented `OP_UPDATE` wipe/iris transitions (`src/vn_vm.cpp`, `src/vn_render.cpp`):** unlocks **1,463** real script transitions (`WIP_LR`, `WIP_RL`, `WIP_BT`, `WIP_TB`, `WIP_MOZV`/`MOZH`, `MOZCIR`, and custom fade durations) using zero-VRAM PSP-safe `fill()` curtains with deferred start clocks (`-1.f`), typewriter pause during transitions, and Confirm (`X`) completing active wipes without skipping unread dialogue.
- **PSP VRAM & GU safety (`src/vn_engine.cpp`):** added `clamp_char_surface()` width guard (`<= 480 px`), `#ifdef __PSP__` 4-sprite VRAM slot cap (protects 5-character group scenes like `00_b003`), and `std::stable_sort` for deterministic Z-order.
- No script rebuild required — just update **`EBOOT.PBP`** (via Luminous Hub or GitHub Releases).
- Synced `kVersion` and `APP_VERSION` to **`1.9.30`**.

> **Note:** No copyrighted game files are included. Supply your own PC copy of the game.

---

## v1.9.29

- **Fixed ghost characters & 2 MB PSP VRAM overflow across location cuts (`src/vn_vm.cpp`):** `OP_CG` now clears active character textures when transitioning between different `bXX*` location backgrounds (e.g. `b19a` → `b18a` / `b20a`), while preserving characters during same-room lighting swaps (`b02a` → `b02c`). Prevents lingering sprites from stacking past the PSP's 2 MB VRAM limit and dropping newly appearing characters (fixes **324** scene cuts across *Yosuga no Sora*).
- **Improved 4:3 sprite framing & edge clamping (`src/vn_render.cpp`):**
  - Tightened auto-distributed spacing in `Original 4:3` mode (`off=72` for 2 sprites, `span=216` for 3+).
  - When 2 characters share the stage and one stays at `x=0` while the other shifts sideways (`|other_x| >= 120`), gently nudges the centered character opposite (`±58px` in 4:3 / `±64px` in wide) and scales offsets proportionally (`105/320` in 4:3) so both stay clearly visible side-by-side.
  - Clamps multi-character positions inside active pillarbox bounds (`stage_x + pad .. stage_x + stage_w - pad`).
- No script rebuild required — just update **`EBOOT.PBP`** (via Luminous Hub or GitHub Releases).
- Synced `kVersion` and `APP_VERSION` to **`1.9.29`**.

> **Note:** No copyrighted game files are included. Supply your own PC copy of the game.

---

## v1.9.28

- **Setup Launcher reliability & Windows/Linux polish (`tools/setup_gui.py`, `tools/setup_base.py`):**
  - Fixed Python 3 `NameError` closure bug in conversion error dialogs.
  - Fixed **Play on PC** inside Linux AppImages (auto-injects bundled `usr/lib/player` into `LD_LIBRARY_PATH`) and Windows `pc_bin` DLL lookup, plus checks for `data/scripts` before launch.
  - Enabled **Windows HiDPI awareness** (`SetProcessDpiAwareness`), safe Windows PSP drive detection (`GetLogicalDrives` + `GetDriveTypeW` + `SetErrorMode`, zero "No Disk" popups), silent `CREATE_NO_WINDOW` `ffmpeg` calls, window icon (`iconphoto`), cross-platform fonts (`Segoe UI` / `Noto Sans`), remembered source/output folders, and `--version` CLI flag.
- Synced `kVersion` and `APP_VERSION` to **`1.9.28`**.

> **Note:** No copyrighted game files are included. Supply your own PC copy of the game.

---

## v1.9.27

- **Performance optimization (`src/vn_engine.cpp`):** added early-return in `VnEngine::set_char()` when the same sprite is already active at the slot (eliminating redundant `IMG_Load()`, RGBA conversion, CPU pixel scans, and VRAM uploads) plus in-memory `s_bottom_pad_cache` per sprite stem.
- Synced `kVersion` and `APP_VERSION` to **`1.9.27`**.

> **Note:** No copyrighted game files are included. Supply your own PC copy of the game.

---

## v1.9.26

- **Fixed long-paragraph truncation & unbroken token overflow:** `SoftText::wrap_px()` now breaks long unbroken tokens safely (UTF-8), and the `Original` textbox wraps once before sizing, raises the line cap to `7`, and auto-expands height cleanly accounting for the speaker header.
- Synced `kVersion` and `APP_VERSION` to **`1.9.26`**.

> **Note:** No copyrighted game files are included. Supply your own PC copy of the game.

---

## v1.9.25

- Synced `kVersion` and installer `APP_VERSION` to **`1.9.25`**.

> **Note:** No copyrighted game files are included. Supply your own PC copy of the game.

---

## v1.9.24

- Added **Screen Mode** (`Original 4:3` default / `Cropped (Fill)` / `Stretched`, saved as `aspect_mode` in `ui.cfg`) with a centered `362×272` `4:3` stage matching the native `800×600` PC release.
- Updated `Original` textbox to match *Yosuga no Sora* PC: **speaker name + mini speaker icon inside top-left** (removed outer floating tab), subtle top-right close glyph, and width fitted to the `4:3` stage (`350px`).
- Wired `OP_ZOOM` smooth background scaling and dynamic `OP_CAMERA` pan margin inside the clipped stage.

## v1.9.23

- Synced all 3 version strings to **`v1.9.23`** (fixed hardcoded `v1.9.10` subtitle and stale `kVersion = "1.9.16"` so subtitle and footer always read `kVersion`).
- Auto-hid the dialogue box and quick bar during `bg_fade_active_ || trans_active_`.
- Ported unified `OP_SHAKE(32)`, `OP_ZOOM(33)`, `OP_FX(34)`, and `OP_TRANSITION(35)` opcodes to match the rest of the Luminous Series.

## v1.9.22

- Added `kMaxSeOggBytes` (`320 KB`) guard before `Mix_LoadWAV()` in `play_se()` / `play_env_se()` to skip 7 oversized SE clips (`324–703 KB`) that can stall or OOM the PSP.

> **Note:** No copyrighted game files are included. Supply your own PC copy of the game.

---

## v1.9.21

- Fixed the 1-frame Auto Mode text flicker when advancing to the next line.
- Added **`Auto: Wait for Voice`** option in Settings (`Display, Fonts & Audio`).

> **Note:** No copyrighted game files are included. Supply your own PC copy of the game.

---

## v1.9.20

- Fixed `Display Font` override so dialogue fonts work independently of `GUI Font`.
- Dynamic `line_h` scaling and auto-sized choice hint pill for `480×272` PSP fit.

> **Note:** No copyrighted game files are included. Supply your own PC copy of the game.

---

# Luminous Rabbit Release Notes

## v1.9.13

### Changed
- **Right-aligned XMB `PIC1.PNG`:** moved all title text, divider, and bunny art to the right (matching the rest of the Luminous Series) so the PSP XMB game icon never covers them.

---

## v1.9.12

### Improved
- **Dynamic word-wrapping choice cards**: synced Milk's auto-wrapping `render_choices()` layout (preserving each game's signature dark palette).
- **Exact choice save/load**: saving right on a decision (`OP_START_SELECT`) now restores the exact choice menu and flags on reload.
- **UTF-8 / Latin-1 polish**: synced `utf8_snap_len()` typewriter clipping and printable Latin-1 support across all 6 Luminous engines.
- **Theme-matched backlog & comment cleanup**: matched backlog cards to each game's palette and cleaned up legacy template comments.

---

## v1.9.11

### Fixed
- **Audio-thread crash (`SIGBUS` / `SIGSEGV` in `ov_read`)**: synced the `SDL_mutex` (`g_voice_mtx` / `VoiceLock`) fix from the newer Luminous Series ports into `LuminousRabbit`.
- **Exact save/load restoration**: `load_state_file()` now restores the exact saved dialogue line and flags without replaying `OP_ON_FLAG` unconditionally.
- **Setup GUI PSP-label routing**: fixed `resolve_install_target()` so drives labeled `PSP` always install into `PSP/GAME/LuminousRabbit/`.
- **AppImage parity**: `LuminousRabbitSetup-x86_64.AppImage` now bundles `EBOOT.PBP` inside `usr/bin/EBOOT.PBP`.

---

## v1.9.10

### Added

- **Unified *Luminous Series* PSP XMB art:** refreshed `PIC1.PNG` (`480×272`) and `ICON0.PNG` (`144×80`) with the matching **Luminous Series** layout, Bitstream Vera Serif + Open Sans typography, soft radial halos, rounded double border, and crisp glow around the bunny mascot.

---

## v1.9.9

### Added

- **Bundled `ffmpeg` (zero manual installs!):** both `LuminousRabbitSetup.exe` (Windows) and `LuminousRabbitSetup-x86_64.AppImage` (Linux) now bundle `ffmpeg` via `imageio-ffmpeg`, so opening movie conversion works completely out of the box.
- **1-click movie install inside `Check & Fix`:** when opening movies are missing and your PC game folder (`parts.xp3`) is selected, **Auto-Fix** now converts `sphere` and `yosuga` straight into fast single-file `video.lrmv` + `audio.ogg` + `meta.txt` (only 6 files copied to PSP USB instead of ~1,967 JPEGs!).

---

## v1.9.8

### Fixed

- **Windows `Check & Fix -> Auto-Fix` hanging on `Rebuilding fixed sprites & Event CGs...`:** previously `repair_install()` passed an empty temporary `work_dir` missing `tlg2png.exe`, causing a silent `SystemExit` inside the worker thread. It now uses the bundled `tlg2png` binary directly via a new `recomposite_existing_data()` fast path: stages all fixed PNGs on your fast PC SSD first (`8% -> 70%`), then copies them sequentially to PSP USB (`70% -> 98%`) with zero FAT32 thrashing, and catches `SystemExit` cleanly so errors are always shown.
- **Backlog / Auto Mode duplicate lines:** `load_state_file()` now loads scenarios with `auto_run=false` before fast-forwarding (stopping line `0` from sneaking into history on resume), and `push_backlog()` deduplicates against the last 16 entries so jumping/reloading never appends a repeated line.

---

## v1.9.7

### Fixed

- **Troubleshooter (`Check & Fix`) window overflow:** made the **PSP / Folder Troubleshooter** dialog larger, resizable (`680×580`), scrollable with mouse wheel support, pinned the progress bar and **Auto-Fix / Re-Scan / Close** buttons to the bottom so they can never get cut off, and wrapped long path details cleanly.

---

## v1.9.6

Use **Update PSP** or **Check & Fix -> Auto-Fix** in the Setup app — no more manual file copying!

### Added

- **1-click sprite & CG sync (`Check & Fix`):** automatically detects old uncomposited sprites (missing `.sprites_composited_v1`) and either syncs fixed `char/` + `bg/` from your local `psp_data/` cache in seconds, or rebuilds the 411 diff sprites + 59 Event CGs directly from your selected PC game folder (`--recomposite`).
- **1-click fast movie sync (`Check & Fix`):** automatically copies ready-made `movies/{sphere,yosuga}/video.lrmv` from your local `psp_data/` cache (or packs legacy `frames/*.jpg` into `video.lrmv`).
- **Guided update prompt:** after **Update PSP** finishes updating `EBOOT.PBP`, it checks for pending sprite/movie upgrades and offers to open **Check & Fix** right away.

---

## v1.9.5

Update your `EBOOT.PBP` via **Update PSP** in the Setup app. If you haven't overwritten `data/char/`, `data/bg/`, and `data/.sprites_composited_v1` from `v1.9.3` yet, do that once too so giant uncomposited face patches are fixed.

### Fixed

- **Off-screen right-edge sprites (e.g., Sora at `x=400` in `00_a004`):** PC 800px horizontal offsets are now softly scaled and clamped to the PSP stage so characters never get pushed halfway off the screen.
- **Simultaneous characters overlapping at center:** when two or more characters appear together with default `x=0`, they now auto-spread symmetrically side-by-side (`148` / `332` for two, evenly spaced for three+).
- **Jumping back to center on expression change:** replacing an existing character sprite with `x=0` / `y=0` now preserves their previous stage position.

---

## v1.9.4

Update your `EBOOT.PBP` via **Update PSP** in the Setup app (saves and settings are kept intact).

### Added

- **Original PC text box style:** new `Box Style` option in **Settings -> Display, Fonts & Audio** lets you switch between `Luminous` (lace & bow card) and `Original PC` — the frosted sky-blue gradient strip with crisp outlined white text and minimal teal-blue advance arrow modeled after the original PC release.

### Changed

- **Cleaner GitHub releases:** release pages now display formatted Markdown notes (matching Ocean Crab's style) instead of a raw one-line commit message.

### Verified

- **Route & decision audit:** checked all 306 compiled `.lrvn` scenarios (`0` missing `OP_CHANGE` targets, `0` invalid `OP_JUMP` targets). All 4 common-route choices (`00_z005`, `00_z008`, `00_z012`, `00_z014`) and route dispatch flags (`Sora`, `Nao`, `Akira`, `Kazuha`, `Motoka`) work properly.

---

## v1.9.3

### Fixed

- **Overlapping characters & giant zoomed-in faces:** `build_psp_data.py` now reads all `char.xp3` and `event.xp3` CSV composite tables (`909` character diff patches + `59` Event CG diff patches) and composites `base + diff` before scaling, fixing 411 character sprites and 59 Event CGs that were previously stretched as standalone face squares.
- **Stuck characters:** mapped all 10 Japanese character names used in `CLEAR_CHAR` and `MOVE` (`548` script calls across the game) to their sprite prefixes so exiting characters are properly cleared.
- **Controls remapping:** added a proper `SEL` icon for `Select`, stopped `L`/`R` scene skip from firing simultaneously when remapped to another action, and updated the bottom quick-bar legend to reflect your live remapped buttons.

### Added

- **Theme rename:** renamed `Twilight Lace` to **`Twilight Haruka`**.
- **HUD toggles:** added `Quick Control Bar` and `Top Status Pill (Scene/Log)` toggles in **Settings -> Display, Fonts & Audio**.
- **Crash log:** automatically records signals, uncaught exceptions, and unclean exits (last screen, scenario, `pc`, background, voice, and movie) to `data/crash.log`.

---

## v1.9.1

### Fixed

- **Voices cutting off on narration:** advancing to an unvoiced narration line now lets the previous voice clip finish playing cleanly instead of cutting it off immediately.
- **Skip mode on fresh saves:** `Skip Read Only` now defaults to off so `Skip` works immediately on unread routes, with `Skip Mode: On/Off` toast feedback.
- **Floating sprite bottoms:** measured bottom transparent padding on sprites so characters (including Sora's `ca10_01l.png`) sit flush with the bottom edge of the screen.

---

## v1.9.0

### Added

- **Fast PSP movie format (`LRMV v1`):** replaces thousands of slow per-frame JPEGs with a single `video.lrmv` file of zlib-compressed `320x180` `RGB565LE` frames for smooth playback on real PSP hardware. `Check & Fix` upgrades legacy JPEG movies automatically.
- **Optional add-ons notice:** prompts on startup if voice acting (`voice.pak`) or opening movies (`data/movies/`) are missing, with a `Don't Ask Again` toggle.
