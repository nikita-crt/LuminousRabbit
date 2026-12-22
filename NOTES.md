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
- **Extractor + herramientas verificadas (2026-12-21)**:
  - `data.xp3` (`5.6 MB`, 354 archivos) y `patch.xp3` (`73 MB`, 748 archivos) extraídos a `/mnt/BIG_GAMES/YosugaNoSoraPSP-work/`.
  - `patch/*.ks` está en **UTF-16LE con BOM** y contiene la **traducción al inglés** (sobrescribe `data/scenario/*.ks`, que está en Shift-JIS).
  - Todos los `.tlg` revisados en `patch/`, `char/`, `event/` y `parts/` son **`TLG6.0\x00raw\x1a`** (en `char`/`event`/`parts` envueltos en `TLG0.0\x00sds\x1a` de 15 bytes).
  - `tools/tlg2png.c`: decodificador TLG6.0 (+ SDS) en C puro (`-Wall -Wextra`, 0 warnings). Incluye tabla `TVPTLG6GolombCompressed` exacta, redondeo `avg2`, orden de canales `(R, G, B)` correcto y diccionario LZSS inicializado de TLG5/6. Verificado pixel-perfect en `bg/B01a.tlg` (`800×600`, `alpha=255.0`) y `patch/B07a.tlg` (`800×600`, `alpha=255.0`).
  - `tools/kag_compile.py`: compila los **306 escenarios** completos (mezclando `patch/` sobre `data/scenario/`) a bytecode binario **`LRVN` v1**: `96,056` instrucciones, `39,292` líneas de diálogo en solo **`3.82 MB`**.
- **Primer `EBOOT.PBP`** (`1.6 MB`): compila con `pspdev v20261203` y arranca limpio en `PPSSPPHeadless` (`480×272`, doble buffer `04000000` / `04044000`).
- Siguiente paso: leer los `.lrvn` dentro del `EBOOT.PBP` para renderizar la **primera escena real** (fondo `B01a` redimensionado a `480×272` + caja de texto + avance con `X` + música `.ogg`).
