# Architecture — Luminous Rabbit

Luminous Rabbit is a native C++17 / SDL2 visual novel runtime built for **PSP (`480×272`)**, with desktop builds for Linux and Windows so you can develop and test without hardware. It contains **no copyrighted game assets**; the Python toolchain converts a user's legal PC copy of *Yosuga no Sora* (KiriKiri 2 / `.xp3`) into compact PSP-ready files.

## Directory Layout

```text
src/
  main.cpp             Entry point, screen state machine, input mapping, crash logger
  vn_engine.hpp/.cpp   Bytecode VM (.lrvn), rendering, backlog, rollback, save/load, voice mutex
  pak_archive.hpp/.cpp Zero-copy LRPK archive reader (binary search over sorted stems)
  music_player.hpp/.cpp BGM/SFX player UI and playback controls
  museum.hpp/.cpp      CG gallery, personal collection export, movie history browser
  soft_ui.hpp/.cpp     Custom anti-aliased UI primitives and embedded font text renderer
  theme.hpp/.cpp       Color palettes, textbox styles, and theme presets
  fonts_embedded.h     Generated bitmap font data (do not edit manually)
  logo_data.h          Generated logo image data (do not edit manually)
  font8x8.h            Tiny fallback debug font

tools/
  xp3_extract.py       Extracts KiriKiri 2 (.xp3) archives from the PC install
  kag_compile.py       Compiles KAG scenario scripts into compact .lrvn bytecode
  pack_pak.py          Packs thousands of voice/asset files into a single LRPK .pak
  convert_movies.py    Transcodes intro/ending movies for PSP playback via ffmpeg
  pack_movie.py        Packs transcoded video frames into the runtime movie format
  build_psp_data.py    End-to-end data pipeline orchestrator
  setup_gui.py         Desktop GUI launcher/installer & PSP troubleshooter
```

## Runtime Data Formats

- **`.lrvn` (Luminous VN bytecode):** Little-endian instruction stream parsed by `VnEngine`. Opcodes cover dialogue (`OP_TEXT`, `OP_HITRET`), visuals (`OP_CG`, `OP_CHAR`, `OP_CLEAR_CHAR`, `OP_CAMERA`, `OP_TONE`), audio (`OP_BGM`, `OP_SE`, `OP_ENV_SE`), flow control (`OP_ADD_SELECT`, `OP_START_SELECT`, `OP_ON_FLAG`, `OP_IF`, `OP_JUMP`), and transitions.
- **`LRPK` (`voice.pak`):** Single-file archive with a 24-byte header (`"LRPK"`, version `1`, entry count, index offset) followed by sorted lowercase stems so the PSP never hits FAT32 directory lookup slowdowns.

## Code Style & Conventions

- C++ formatting follows `.clang-format` (LLVM base, 4-space indent, 110-column limit, no single-line `if` statements or loops).
- Run `clang-format -i src/*.cpp src/*.hpp` after editing C++ files.
- Keep `fonts_embedded.h` and `logo_data.h` out of formatting runs.
- Keep audio/voice streaming thread-safe with `VoiceLock` (`SDL_mutex`) around `vorbisfile` reads.

## Building

- **PSP (`EBOOT.PBP`):** Built via `pspdev` / CMake (`-DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake`).
- **Desktop (Linux/Windows):** Built via standard CMake with SDL2, SDL2_image, SDL2_mixer, vorbisfile, and zlib.
- **CI:** `.github/workflows/build.yml` produces the PSP `EBOOT.PBP`, Windows `.exe`, and Linux AppImage on tagged releases.
