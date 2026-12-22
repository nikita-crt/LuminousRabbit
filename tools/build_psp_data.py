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
from concurrent.futures import ThreadPoolExecutor, as_completed
import io
import os
import shutil
import struct
import subprocess
import sys
import threading
import time
from pathlib import Path
from typing import Dict, List, Optional, Set, Tuple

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


def _hidden_subprocess_kwargs() -> dict:
    """Prevent flashing black CMD windows when invoked from a Windows --windowed GUI."""
    if os.name == "nt":
        si = subprocess.STARTUPINFO()
        si.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        si.wShowWindow = 0  # SW_HIDE
        return {"creationflags": 0x08000000, "startupinfo": si}  # CREATE_NO_WINDOW
    return {}


def convert_image(
    tlg2png: Path,
    tmp_dir: Path,
    raw: bytes,
    entry_name: str,
    dest: Path,
    is_char: bool,
    optimize: bool = False,
) -> bool:
    if dest.is_file():
        return True
    dest.parent.mkdir(parents=True, exist_ok=True)
    ext = Path(entry_name).suffix.lower()
    tag = f"{dest.parent.name}_{dest.stem}_{os.getpid()}_{threading.get_ident()}"
    tmp_out = dest.with_suffix(".tmp.png")
    if ext == ".tlg":
        tmp_tlg = tmp_dir / f"{tag}.tlg"
        tmp_png = tmp_dir / f"{tag}.png"
        tmp_tlg.write_bytes(raw)
        res = subprocess.run(
            [str(tlg2png), str(tmp_tlg), str(tmp_png)],
            capture_output=True,
            **_hidden_subprocess_kwargs(),
        )
        tmp_tlg.unlink(missing_ok=True)
        if res.returncode != 0 or not tmp_png.is_file():
            tmp_png.unlink(missing_ok=True)
            print(f"  WARN: failed to decode {entry_name}", file=sys.stderr)
            return False
        try:
            with Image.open(tmp_png) as img:
                out_img = resize_char(img) if is_char else resize_bg(img)
                out_img.save(tmp_out, format="PNG", optimize=optimize, compress_level=6 if optimize else 3)
            tmp_out.replace(dest)
        finally:
            tmp_png.unlink(missing_ok=True)
            tmp_out.unlink(missing_ok=True)
        return True
    if ext == ".png":
        try:
            with Image.open(io.BytesIO(raw)) as img:
                out_img = resize_char(img) if is_char else resize_bg(img)
                out_img.save(tmp_out, format="PNG", optimize=optimize, compress_level=6 if optimize else 3)
            tmp_out.replace(dest)
        finally:
            tmp_out.unlink(missing_ok=True)
        return True
    return False


def run_build(
    game_dir: Path,
    work_dir: Path,
    out_dir: Optional[Path] = None,
    scenarios: Optional[List[str]] = None,
    jobs: Optional[int] = None,
    optimize_png: bool = False,
    include_voices: bool = False,
    progress_cb: Optional[Callable[[str, int, int], None]] = None,
    cancel_flag: Optional[threading.Event] = None,
) -> int:
    def check_cancel() -> None:
        if cancel_flag is not None and cancel_flag.is_set():
            raise RuntimeError("Cancelled by user.")

    t0 = time.monotonic()
    n_jobs = jobs if jobs is not None else min(12, os.cpu_count() or 4)
    out = out_dir or (work_dir / "psp_data")
    tlg2png = work_dir / "bin" / ("tlg2png.exe" if os.name == "nt" else "tlg2png")
    if not tlg2png.is_file():
        alt = work_dir / "bin" / "tlg2png"
        tlg2png = alt if alt.is_file() else work_dir / "bin" / "tlg2png.exe"
    if not tlg2png.is_file():
        raise SystemExit(f"Missing {tlg2png} — compile tools/tlg2png.c first.")

    scripts_src = work_dir / "compiled" / "scripts"
    scripts_out = out / "scripts"
    scripts_out.mkdir(parents=True, exist_ok=True)

    wanted = [s.removesuffix(".lrvn").removesuffix(".ks") for s in (scenarios or [])]
    if not wanted:
        wanted = sorted(p.stem for p in scripts_src.glob("*.lrvn"))

    cgs: Set[str] = set()
    chars: Set[str] = set()
    bgms: Set[str] = set()
    ses: Set[str] = set()
    copied_scripts: List[str] = []

    for stem in wanted:
        check_cancel()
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
    print(f"Scanned {len(copied_scripts)} scripts: refs bg/cg={len(cgs)} char={len(chars)} bgm={len(bgms)} se={len(ses)}", flush=True)

    # Index archives in priority order (patch overrides parts/event/char).
    patch_p = game_dir / "patch.xp3"
    parts_p = game_dir / "parts.xp3"
    event_p = game_dir / "event.xp3"
    char_p = game_dir / "char.xp3"

    patch_idx = index_archive(patch_p)
    parts_idx = index_archive(parts_p)
    event_idx = index_archive(event_p)
    char_idx = index_archive(char_p)

    tmp_dir = work_dir / "tmp_conv"
    tmp_dir.mkdir(parents=True, exist_ok=True)

    archive_locks: Dict[Path, threading.Lock] = {
        patch_p: threading.Lock(),
        parts_p: threading.Lock(),
        event_p: threading.Lock(),
        char_p: threading.Lock(),
    }
    archive_handles: Dict[Path, object] = {}

    def read_xp3(ap: Path, entry: xp3_extract.Entry) -> bytes:
        with archive_locks[ap]:
            fp = archive_handles.get(ap)
            if fp is None:
                fp = ap.open("rb", buffering=1024 * 1024)
                archive_handles[ap] = fp
            return xp3_extract.read_entry(fp, entry)

    def find_img(name: str, is_char: bool) -> Optional[Tuple[Path, xp3_extract.Entry]]:
        key = name.lower()
        order = [(patch_p, patch_idx), (char_p, char_idx)] if is_char else [(patch_p, patch_idx), (event_p, event_idx), (parts_p, parts_idx)]
        for ap, idx in order:
            for ext in (".tlg", ".png"):
                e = idx.get(f"{key}{ext}")
                if e is not None:
                    return ap, e
        return None

    def process_batch(names: Set[str], subdir: str, is_char: bool, label: str) -> Tuple[int, List[str]]:
        missing: List[str] = []
        todo: List[Tuple[str, Path, xp3_extract.Entry, Path]] = []
        seen_dest: Set[Path] = set()
        done = 0
        for name in sorted(names):
            dest = out / subdir / f"{name.lower()}.png"
            if dest in seen_dest:
                continue
            seen_dest.add(dest)
            if dest.is_file():
                done += 1
                continue
            found = find_img(name, is_char)
            if found is None:
                missing.append(name)
                continue
            todo.append((name, found[0], found[1], dest))

        if not todo:
            return done, missing

        print(f"Converting {len(todo)} {label} images ({done} already cached, jobs={n_jobs})...", flush=True)
        failed: List[str] = []
        completed = 0

        def worker(item: Tuple[str, Path, xp3_extract.Entry, Path]) -> Tuple[str, bool]:
            if cancel_flag is not None and cancel_flag.is_set():
                return item[0], False
            name, ap, entry, dest = item
            raw = read_xp3(ap, entry)
            if cancel_flag is not None and cancel_flag.is_set():
                return name, False
            ok = convert_image(tlg2png, tmp_dir, raw, entry.name, dest, is_char, optimize=optimize_png)
            return name, ok

        pool = ThreadPoolExecutor(max_workers=max(1, n_jobs))
        try:
            futures = [pool.submit(worker, item) for item in todo]
            for fut in as_completed(futures):
                if cancel_flag is not None and cancel_flag.is_set():
                    pool.shutdown(wait=False, cancel_futures=True)
                    raise RuntimeError("Cancelled by user.")
                name, ok = fut.result()
                completed += 1
                if ok:
                    done += 1
                else:
                    failed.append(name)
                if progress_cb is not None and (completed % 10 == 0 or completed == len(todo)):
                    progress_cb(label, completed, len(todo))
                if completed % 100 == 0 or completed == len(todo):
                    print(f"  {label}: {completed}/{len(todo)} ({time.monotonic() - t0:.1f}s)", flush=True)
        finally:
            pool.shutdown(wait=cancel_flag is None or not cancel_flag.is_set(), cancel_futures=True)

        return done, missing + failed

    n_cg, missing_cg = process_batch(cgs, "bg", False, "bg/cg")
    n_char, missing_char = process_batch(chars, "char", True, "char")

    def copy_ogg(name: str, subdir: str) -> bool:
        base = name.lower()
        candidates = [f"{base}.ogg"]
        if subdir == "se" and base.isdigit():
            candidates.append(f"se{base}.ogg")
        for ap, idx in ((patch_p, patch_idx), (parts_p, parts_idx)):
            for key in candidates:
                e = idx.get(key)
                if e is not None:
                    dest = out / subdir / f"{base}.ogg"
                    if not dest.is_file():
                        dest.parent.mkdir(parents=True, exist_ok=True)
                        dest.write_bytes(read_xp3(ap, e))
                    return True
        return False

    missing_bgm: List[str] = []
    n_bgm = 0
    for name in sorted(bgms):
        check_cancel()
        if copy_ogg(name, "bgm"):
            n_bgm += 1
        else:
            missing_bgm.append(name)

    missing_se: List[str] = []
    n_se = 0
    for name in sorted(ses):
        check_cancel()
        if copy_ogg(name, "se"):
            n_se += 1
        else:
            missing_se.append(name)

    n_voice = 0
    if include_voices:
        voice_p = game_dir / "voice.xp3"
        if voice_p.is_file():
            voice_out = out / "voice"
            voice_out.mkdir(parents=True, exist_ok=True)
            print("Extracting optional voice.xp3 .ogg files...", flush=True)
            with voice_p.open("rb") as fp:
                for entry in xp3_extract.open_xp3(voice_p):
                    check_cancel()
                    ep = Path(entry.name)
                    if ep.suffix.lower() != ".ogg":
                        continue
                    dest = voice_out / f"{ep.stem.lower()}.ogg"
                    if not dest.is_file():
                        dest.write_bytes(xp3_extract.read_entry(fp, entry))
                    n_voice += 1
            print(f"  voices={n_voice}", flush=True)

    shutil.rmtree(tmp_dir, ignore_errors=True)
    for fp in archive_handles.values():
        try:
            fp.close()  # type: ignore[attr-defined]
        except Exception:
            pass

    solid_bg_count = 0
    filtered_missing_cg: List[str] = []
    for item in missing_cg:
        low = item.lower()
        if low in ("black", "white") or (item.count(",") == 2 and all(p.strip().isdigit() for p in item.split(","))):
            solid_bg_count += 1
        else:
            filtered_missing_cg.append(item)

    elapsed = time.monotonic() - t0
    print(f"PSP data ready in {out} ({elapsed:.1f}s)")
    print(f"  scripts={len(copied_scripts)} bg/cg={n_cg}/{len(cgs)} (solid={solid_bg_count}) char={n_char}/{len(chars)} bgm={n_bgm}/{len(bgms)} se={n_se}/{len(ses)}")
    for label, items in (("bg/cg", filtered_missing_cg), ("char", missing_char), ("bgm", missing_bgm), ("se", missing_se)):
        if items:
            sample = ", ".join(items[:12])
            extra = f" ... (+{len(items) - 12} more)" if len(items) > 12 else ""
            print(f"  missing {label} ({len(items)}): {sample}{extra}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Build PSP-ready data/ folder for Luminous Rabbit.")
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--out", type=Path, default=None)
    parser.add_argument("--scenarios", nargs="*", default=None, help="Scenario stems (default: all)")
    parser.add_argument("--jobs", type=int, default=min(12, os.cpu_count() or 4), help="Parallel worker threads")
    parser.add_argument("--optimize-png", action="store_true", help="Run slower Pillow PNG optimize pass")
    parser.add_argument("--include-voices", action="store_true", help="Also extract voice.xp3 .ogg lines (~900 MB)")
    args = parser.parse_args()
    return run_build(
        game_dir=args.game_dir,
        work_dir=args.work,
        out_dir=args.out,
        scenarios=args.scenarios,
        jobs=args.jobs,
        optimize_png=args.optimize_png,
        include_voices=args.include_voices,
    )


if __name__ == "__main__":
    raise SystemExit(main())
