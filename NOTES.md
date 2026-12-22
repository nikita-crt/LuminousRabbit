# Luminous Rabbit — bitácora

## 2026-12-21 — arranque del proyecto

- Repo `santiagoarce-rgb/LuminousRabbit` creado en **privado** (con aviso 18+ / NSFW y contenido sensible en `README.md`).
- Espacio verificado: SSD `/` con `8.2 GB` libres, HDD `/mnt/BIG_GAMES` con `101 GB` libres (`30 GB` RAM, `16` hilos).
- `pspdev` (`v20261203` oficial precompilado) instalado en `/mnt/BIG_GAMES/pspdev`.
- Carpeta de trabajo en `/mnt/BIG_GAMES/YosugaNoSoraPSP-work`.
- Analizados los 7 archivos `.xp3` de la copia de PC (`/mnt/BIG_GAMES/ROMS/Yosuga no Sora/Yosuga no Sora`, `1.8 GB`, KiriKiri 2 / TVP):
  - `xp3filter.tjs` es XOR simple por `adlr & 0xFF`.
  - Índices XP3 v2 estándar comprimidos en `zlib`, sin ofuscación de nombres.
  - `data.xp3`: 307 `.ks`, 46 `.tjs`
  - `patch.xp3`: 305 `.ks`, 384 `.tlg`, 48 `.tft`, 10 `.tjs`, 1 `.ogg`
  - `char.xp3`: 1,745 `.tlg`, 65 `.csv`
  - `event.xp3`: 228 `.tlg`, 79 `.csv`
  - `parts.xp3`: 1,264 `.tlg`, 142 `.ogg`, 57 `.png`, 30 `.tft`, 19 `.sli`, 2 `.mpg`
  - `voice.xp3`: 17,555 `.ogg`
  - `win11fix_yns.xp3`: 2 `.avi`
- Logo provisional generado (el usuario pasará su dibujo a mano después).
- Siguiente paso: `EBOOT.PBP` inicial con launcher + menú del Museo Digital en `480×272` y extractor/conversor `tools/xp3_extract.py`.
