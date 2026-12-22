#!/usr/bin/env python3
"""Build a compact PSP-ready data/ folder from local Yosuga no Sora XP3 archives.

Uses tlg2png (compiled from tools/tlg2png.c) to decode TLG6 images, resizes
backgrounds/CGs to 480x272 and character sprites to fit height 272 while
preserving transparency, copies Ogg Vorbis BGM/SFX, and copies compiled .lrvn
scripts. Always write output outside the git repository.

Usage:
    python3 tools/build_psp_data.py \
        --game-dir "/mnt/BIG_GAMES/ROMS/Yosuga no Sora/Yosuga no Sora" \
        --work /mnt/BIG_GAMES/YosugaNoSoraPSP-work \
        --scenarios 00_a001 00_a002
"""

from __future__ import annotations

import argparse
import shutil
import struct
import subprocess
import sys
from pathlib import Path
from typing import Dict, List, Set, Tuple

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import xp3_extract

PSP_W, PSP_H = 480, 272
OP_CG, OP_CHAR, OP_BGM, OP_SE = 3, 4, 7, 9


def read_lrvn_refs(path: Path) -> Tuple[Set[str], Set[str], Set[str], Set[str]]:
    d = path.read_bytes()
    magic, ver, op_count, _st_bytes = struct.unpack_from("<4sIII", d, 0)
    if magic != b"LRVN" or ver != 1:
        raise ValueError(f"{path}: invalid LRVN header")
    pos = 16
    ops = []
    for _ in range(op_count):
        op, argc, _ = struct.unpack_from("<BBH", d, pos)
        pos += 4
        args = struct.unpack_from(f"<{argc}I", d, pos)
        pos += 4 * argc
        ops.append((op, args))
    scount = struct.unpack_from("<I", d, pos)[0]
    pos += 4
    stab: List[str] = []
    for _ in range(scount):
        ln = struct.unpack_from("<H", d, pos)[0]
        pos += 2
        stab.append(d[pos : pos + ln].decode("utf-8", errors="replace"))
        pos += ln
    cgs, chars, bgms, ses = set(), set(), set(), set()
    for op, args in ops:
        if not args or args[0] >= len(stab):
            continue
        val = stab[args[0]].strip()
        if not val:
            continue
        if op == OP_CG:
            cgs.add(val)
        elif op == OP_CHAR:
            chars.add(val)
        elif op == OP_BGM:
            bgms.add(val)
        elif op == OP_SE:
            ses.add(val)
    return cgs, chars, bgms, ses


def index_archive(path: Path) -> Dict[str, xp3_extract.Entry]:
    by_stem: Dict[str, xp3_extract.Entry] = {}
    for entry in xp3_extract.open_xp3(path):
        p = Path(entry.name)
        key = p.stem.lower()
        ext = p.suffix.lower()
        if ext in (".tlg", ".png", ".ogg"):
            by_stem[f"{key}{ext}"] = entry
    return by_stem


def resize_bg(img: Image.Image) -> Image.Image:
    # Center-crop/cover to exact 480x272 without stretching.
    img = img.convert("RGB")
    src_w, src_h = img.size
    scale = max(PSP_W / src_w, PSP_H / src_h)
    nw, nh = max(PSP_W, round(src_w * scale)), max(PSP_H, round(src_h * scale))
    resized = img.resize((nw, nh), Image.Resampling.LANCZOS)
    left = (nw - PSP_W) // 2
    top = (nh - PSP_H) // 2
    return resized.crop((left, top, left + PSP_W, top + PSP_H))


def resize_char(img: Image.Image) -> Image.Image:
    img = img.convert("RGBA")
    src_w, src_h = img.size
    scale = PSP_H / src_h
    nw = max(1, round(src_w * scale))
    return img.resize((nw, PSP_H), Image.Resampling.LANCZOS)


def convert_image(
    tlg2png: Path,
    tmp_dir: Path,
    archive_path: Path,
    entry: xp3_extract.Entry,
    dest: Path,
    is_char: bool,
) -> bool:
    if dest.is_file():
        return True
    dest.parent.mkdir(parents=True, exist_ok=True)
    with archive_path.open("rb") as fp:
        raw = xp3_extract.read_entry(fp, entry)
    ext = Path(entry.name).suffix.lower()
    if ext == ".tlg":
        tmp_tlg = tmp_dir / f"{entry.adlr:08x}.tlg"
        tmp_png = tmp_dir / f"{entry.adlr:08x}.png"
        tmp_tlg.write_bytes(raw)
        res = subprocess.run([str(tlg2png), str(tmp_tlg), str(tmp_png)], capture_output=True)
        tmp_tlg.unlink(missing_ok=True)
        if res.returncode != 0 or not tmp_png.is_file():
            tmp_png.unlink(missing_ok=True)
            print(f"  WARN: failed to decode {entry.name}", file=sys.stderr)
            return False
        img = Image.open(tmp_png)
        out_img = resize_char(img) if is_char else resize_bg(img)
        out_img.save(dest, optimize=True)
        tmp_png.unlink(missing_ok=True)
        return True
    if ext == ".png":
        tmp_png = tmp_dir / f"{entry.adlr:08x}.png"
        tmp_png.write_bytes(raw)
        img = Image.open(tmp_png)
        out_img = resize_char(img) if is_char else resize_bg(img)
        out_img.save(dest, optimize=True)
        tmp_png.unlink(missing_ok=True)
        return True
    return False


def main() -> int:
    parser = argparse.ArgumentParser(description="Build PSP-ready data/ folder for Luminous Rabbit.")
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--out", type=Path, default=None)
    parser.add_argument("--scenarios", nargs="*", default=None, help="Scenario stems (default: all)")
    args = parser.parse_args()

    out = args.out or (args.work / "psp_data")
    tlg2png = args.work / "bin" / "tlg2png"
    if not tlg2png.is_file():
        raise SystemExit(f"Missing {tlg2png} — compile tools/tlg2png.c first.")

    scripts_src = args.work / "compiled" / "scripts"
    scripts_out = out / "scripts"
    scripts_out.mkdir(parents=True, exist_ok=True)

    wanted = [s.removesuffix(".lrvn").removesuffix(".ks") for s in (args.scenarios or [])]
    if not wanted:
        wanted = sorted(p.stem for p in scripts_src.glob("*.lrvn"))

    cgs: Set[str] = set()
    chars: Set[str] = set()
    bgms: Set[str] = set()
    ses: Set[str] = set()
    copied_scripts: List[str] = []

    for stem in wanted:
        src = scripts_src / f"{stem}.lrvn"
        if not src.is_file():
            continue
        shutil.copy2(src, scripts_out / src.name)
        copied_scripts.append(stem)
        sc, ch, bg, se = read_lrvn_refs(src)
        cgs |= sc
        chars |= ch
        bgms |= bg
        ses |= se

    (scripts_out / "order.txt").write_text("\n".join(copied_scripts) + "\n", encoding="utf-8")

    # Index archives in priority order (patch overrides parts/event/char).
    patch_p = args.game_dir / "patch.xp3"
    parts_p = args.game_dir / "parts.xp3"
    event_p = args.game_dir / "event.xp3"
    char_p = args.game_dir / "char.xp3"

    patch_idx = index_archive(patch_p)
    parts_idx = index_archive(parts_p)
    event_idx = index_archive(event_p)
    char_idx = index_archive(char_p)

    tmp_dir = args.work / "tmp_conv"
    tmp_dir.mkdir(parents=True, exist_ok=True)

    def find_img(name: str, is_char: bool) -> Tuple[Path, xp3_extract.Entry] | None:
        key = name.lower()
        order = [(patch_p, patch_idx), (char_p, char_idx)] if is_char else [(patch_p, patch_idx), (event_p, event_idx), (parts_p, parts_idx)]
        for ap, idx in order:
            for ext in (".tlg", ".png"):
                e = idx.get(f"{key}{ext}")
                if e is not None:
                    return ap, e
        return None

    n_cg = 0
    for name in sorted(cgs):
        found = find_img(name, False)
        if found and convert_image(tlg2png, tmp_dir, found[0], found[1], out / "bg" / f"{name.lower()}.png", False):
            n_cg += 1

    n_char = 0
    for name in sorted(chars):
        found = find_img(name, True)
        if found and convert_image(tlg2png, tmp_dir, found[0], found[1], out / "char" / f"{name.lower()}.png", True):
            n_char += 1

    def copy_ogg(name: str, subdir: str) -> bool:
        key = f"{name.lower()}.ogg"
        for ap, idx in ((patch_p, patch_idx), (parts_p, parts_idx)):
            e = idx.get(key)
            if e is not None:
                dest = out / subdir / key
                if not dest.is_file():
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    with ap.open("rb") as fp:
                        dest.write_bytes(xp3_extract.read_entry(fp, e))
                return True
        return False

    n_bgm = sum(copy_ogg(name, "bgm") for name in sorted(bgms))
    n_se = sum(copy_ogg(name, "se") for name in sorted(ses))
    shutil.rmtree(tmp_dir, ignore_errors=True)

    print(f"PSP data ready in {out}")
    print(f"  scripts={len(copied_scripts)} bg/cg={n_cg}/{len(cgs)} char={n_char}/{len(chars)} bgm={n_bgm}/{len(bgms)} se={n_se}/{len(ses)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
