#!/usr/bin/env python3
"""Luminous Rabbit Setup — GUI & CLI converter for Windows / Linux.

Takes the user's own legally obtained PC copy of Yosuga no Sora and prepares a
ready-to-play folder containing:
  - data/                (306 compiled scripts, 480x272 BG/CG, sprites, BGM, SFX, optional voices & movies)
  - EBOOT.PBP            (copied from alongside this installer, ready for PSP / PPSSPP)
  - LuminousRabbit.exe   (copied from alongside this installer, optional native PC launch)

Zero game files are ever bundled with this tool.

Usage:
    python3 tools/setup_gui.py                                  # Launch GUI
    python3 tools/setup_gui.py --cli --game-dir DIR --out OUT   # Headless CLI mode
"""

from __future__ import annotations

import argparse
import os
import platform
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path
from typing import Callable, Optional


def resource_dir() -> Path:
    if hasattr(sys, "_MEIPASS"):
        return Path(getattr(sys, "_MEIPASS"))
    return Path(__file__).resolve().parent


def app_dir() -> Path:
    if getattr(sys, "frozen", False):
        return Path(sys.executable).resolve().parent
    return Path(__file__).resolve().parent.parent


def find_tlg2png() -> Optional[Path]:
    exe = "tlg2png.exe" if os.name == "nt" else "tlg2png"
    candidates = [
        resource_dir() / exe,
        resource_dir() / "bin" / exe,
        app_dir() / exe,
        app_dir() / "bin" / exe,
        Path("/mnt/BIG_GAMES/YosugaNoSoraPSP-work/bin") / exe,
    ]
    for c in candidates:
        if c.is_file():
            return c
    which = shutil.which(exe)
    return Path(which) if which else None


def find_ffmpeg() -> Optional[Path]:
    exe = "ffmpeg.exe" if os.name == "nt" else "ffmpeg"
    for base in (app_dir(), app_dir() / "bin", resource_dir()):
        cand = base / exe
        if cand.is_file():
            return cand
    found = shutil.which("ffmpeg")
    return Path(found) if found else None


def ensure_tools_on_path() -> None:
    for p in (str(resource_dir()), str(Path(__file__).resolve().parent)):
        if p not in sys.path:
            sys.path.insert(0, p)


def validate_game_dir(game_dir: Path) -> tuple[bool, list[str], dict[str, bool]]:
    required = ["data.xp3", "patch.xp3", "char.xp3", "event.xp3", "parts.xp3"]
    optional = ["voice.xp3"]
    status: dict[str, bool] = {}
    missing: list[str] = []
    for name in required:
        ok = (game_dir / name).is_file()
        status[name] = ok
        if not ok:
            missing.append(name)
    for name in optional:
        status[name] = (game_dir / name).is_file()
    return (len(missing) == 0), missing, status


def _extract_archive_to(xp3_path: Path, out_dir: Path, log: Callable[[str], None]) -> int:
    ensure_tools_on_path()
    import xp3_extract

    entries = xp3_extract.open_xp3(xp3_path)
    out_dir.mkdir(parents=True, exist_ok=True)
    count = 0
    with xp3_path.open("rb") as fp:
        for entry in entries:
            rel = entry.name.replace("\\", "/").lstrip("/")
            if rel.startswith("$$$") or ".." in Path(rel).parts:
                continue
            dest = out_dir / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(xp3_extract.read_entry(fp, entry))
            count += 1
    log(f"Extracted {xp3_path.name}: {count} files")
    return count


def _compile_all_scripts(work_dir: Path, log: Callable[[str], None]) -> int:
    ensure_tools_on_path()
    import kag_compile

    data_sc = work_dir / "data" / "scenario"
    patch_dir = work_dir / "patch"
    out_dir = work_dir / "compiled" / "scripts"
    out_dir.mkdir(parents=True, exist_ok=True)

    sources: dict[str, Path] = {}
    if data_sc.is_dir():
        for p in sorted(data_sc.glob("*.ks")):
            sources[p.stem.lower()] = p
    if patch_dir.is_dir():
        for p in sorted(patch_dir.glob("*.ks")):
            sources[p.stem.lower()] = p

    compiled = 0
    for stem in sorted(sources.keys()):
        txt = kag_compile.read_text(sources[stem])
        ops, strings = kag_compile.compile_script(txt)
        (out_dir / f"{stem}.lrvn").write_bytes(kag_compile.encode_lrvn(ops, strings))
        compiled += 1
    log(f"Compiled {compiled} LRVN scenarios")
    return compiled


def is_removable_drive(path: Path) -> bool:
    s = str(path).replace("\\", "/").lower()
    if "/psp/game" in s or s.startswith("ms0:"):
        return True
    if os.name == "nt":
        try:
            import ctypes

            drive = path.resolve().anchor
            if drive:
                # DRIVE_REMOVABLE == 2
                return ctypes.windll.kernel32.GetDriveTypeW(drive) == 2
        except Exception:
            pass
    return False


def fast_copy_tree(
    src_root: Path,
    dst_root: Path,
    progress: Callable[[float, str], None],
    check_cancel: Callable[[], None],
    base_frac: float,
    span_frac: float,
    label: str,
) -> tuple[int, int]:
    """Sequential 1 MB buffered copy from fast local staging to destination (e.g. PSP USB)."""
    files: list[tuple[Path, Path, int]] = []
    total_bytes = 0
    for dirpath, _dirnames, filenames in os.walk(src_root):
        dp = Path(dirpath)
        rel_dir = dp.relative_to(src_root)
        target_dir = dst_root / rel_dir
        target_dir.mkdir(parents=True, exist_ok=True)
        for fname in sorted(filenames):
            sp = dp / fname
            tp = target_dir / fname
            sz = sp.stat().st_size
            files.append((sp, tp, sz))
            total_bytes += sz

    copied_files = 0
    copied_bytes = 0
    total_files = max(1, len(files))
    total_bytes_safe = max(1, total_bytes)
    t_start = time.monotonic()
    last_ui = t_start
    buf_size = 1024 * 1024

    for sp, tp, sz in files:
        if tp.is_file() and tp.stat().st_size == sz:
            copied_files += 1
            copied_bytes += sz
            continue
        with sp.open("rb", buffering=buf_size) as fin, tp.open("wb", buffering=buf_size) as fout:
            shutil.copyfileobj(fin, fout, length=buf_size)
        copied_files += 1
        copied_bytes += sz
        now = time.monotonic()
        if now - last_ui >= 0.25 or copied_files == total_files:
            check_cancel()
            last_ui = now
            elapsed = max(0.01, now - t_start)
            speed_mb = (copied_bytes / (1024 * 1024)) / elapsed
            rem_bytes = max(0, total_bytes - copied_bytes)
            eta_s = int(rem_bytes / max(1.0, copied_bytes / elapsed))
            frac = base_frac + span_frac * (copied_bytes / total_bytes_safe)
            progress(
                frac,
                f"{label} ({copied_files:,}/{total_files:,} files · {speed_mb:.1f} MB/s · ETA {eta_s}s)...",
            )
    return copied_files, copied_bytes


def run_conversion(
    game_dir: Path,
    out_dir: Path,
    include_voices: bool,
    include_movies: bool,
    progress: Callable[[float, str], None],
    log: Callable[[str], None],
    cancel_flag: Optional[threading.Event] = None,
) -> Path:
    ensure_tools_on_path()
    import build_psp_data
    import xp3_extract

    ok, missing, status = validate_game_dir(game_dir)
    if not ok:
        raise RuntimeError("Missing required archive(s): " + ", ".join(missing))

    tlg2png = find_tlg2png()
    if tlg2png is None:
        raise RuntimeError("Could not find tlg2png decoder binary.")

    out_dir.mkdir(parents=True, exist_ok=True)
    data_out = out_dir / "data"
    data_out.mkdir(parents=True, exist_ok=True)
    removable = is_removable_drive(out_dir)

    def check_cancel() -> None:
        if cancel_flag is not None and cancel_flag.is_set():
            raise RuntimeError("Cancelled by user.")

    t0 = time.monotonic()
    with tempfile.TemporaryDirectory(prefix="luminous_rabbit_") as tmp_str:
        work = Path(tmp_str)
        # Always convert & extract into fast local SSD/HDD staging first — writing 20,000+
        # small files directly over PSP USB 2.0 is 10x–30x slower and triggers AV thrashing.
        staged_data = work / "staged_data"
        staged_data.mkdir(parents=True, exist_ok=True)
        if removable:
            log("Removable/PSP USB drive detected — converting locally first for speed, then copying!")

        (work / "bin").mkdir(parents=True, exist_ok=True)
        local_tlg = work / "bin" / tlg2png.name
        shutil.copy2(tlg2png, local_tlg)
        if os.name != "nt":
            try:
                local_tlg.chmod(local_tlg.stat().st_mode | 0o111)
            except OSError:
                pass
        # Copy companion DLLs if sitting alongside tlg2png.exe (Windows)
        if os.name == "nt":
            for dll in tlg2png.parent.glob("*.dll"):
                shutil.copy2(dll, work / "bin" / dll.name)

        progress(0.05, "Extracting data.xp3...")
        _extract_archive_to(game_dir / "data.xp3", work / "data", log)
        check_cancel()

        progress(0.14, "Extracting patch.xp3 (English script & assets)...")
        _extract_archive_to(game_dir / "patch.xp3", work / "patch", log)
        check_cancel()

        progress(0.24, "Compiling 306 story scenarios...")
        _compile_all_scripts(work, log)
        check_cancel()

        progress(0.28, "Converting images, backgrounds, sprites, BGM & SFX (local SSD/HDD)...")
        log("Running multi-threaded PSP asset builder (480x272)...")
        jobs = max(2, min(12, os.cpu_count() or 4))
        old_argv = sys.argv[:]
        try:
            sys.argv = [
                "build_psp_data.py",
                "--game-dir", str(game_dir),
                "--work", str(work),
                "--out", str(staged_data),
                "--jobs", str(jobs),
            ]
            build_psp_data.main()
        finally:
            sys.argv = old_argv
        check_cancel()

        if include_voices and status.get("voice.xp3"):
            voice_p = game_dir / "voice.xp3"
            voice_out = staged_data / "voice"
            voice_out.mkdir(parents=True, exist_ok=True)
            entries = [e for e in xp3_extract.open_xp3(voice_p) if Path(e.name).suffix.lower() == ".ogg"]
            total = max(1, len(entries))
            progress(0.50, f"Extracting {total:,} voice lines locally...")
            # Skip already-present voices on destination so re-runs are near-instant.
            existing_dst = data_out / "voice"
            with voice_p.open("rb", buffering=4 * 1024 * 1024) as fp:
                for i, entry in enumerate(entries, 1):
                    if i % 500 == 0 or i == total:
                        check_cancel()
                        frac = 0.50 + 0.18 * (i / total)
                        progress(frac, f"Extracting voices locally ({i:,} / {total:,})...")
                    fname = f"{Path(entry.name).stem.lower()}.ogg"
                    if (existing_dst / fname).is_file() and (existing_dst / fname).stat().st_size > 0:
                        continue
                    (voice_out / fname).write_bytes(xp3_extract.read_entry(fp, entry))
            log(f"Voices staged: {len(entries):,} .ogg files")
        elif include_voices:
            log("Note: voice.xp3 not found — skipped voices.")

        if include_movies:
            ffmpeg = find_ffmpeg()
            if ffmpeg is not None:
                progress(0.70, "Converting opening movies (ffmpeg)...")
                try:
                    import convert_movies

                    movies_out = staged_data / "movies"
                    parts_p = game_dir / "parts.xp3"
                    with tempfile.TemporaryDirectory(prefix="lr_mov_") as mtmp:
                        with parts_p.open("rb", buffering=1024 * 1024) as fp:
                            for entry in xp3_extract.open_xp3(parts_p):
                                ep = Path(entry.name)
                                if ep.suffix.lower() in (".mpg", ".mpeg") and ep.stem.lower() in ("sphere", "yosuga"):
                                    check_cancel()
                                    tmp_mpg = Path(mtmp) / ep.name
                                    tmp_mpg.write_bytes(xp3_extract.read_entry(fp, entry))
                                    log(f"Converting movie {ep.name}...")
                                    convert_movies.convert_one(tmp_mpg, movies_out / ep.stem.lower(), 15)
                except Exception as exc:
                    log(f"Movie conversion skipped: {exc}")
            else:
                log("ffmpeg not found — skipping opening movies (optional).")

        copy_label = "Copying to PSP (USB)" if removable else "Writing final data/"
        log(f"{copy_label}...")
        n_copied, n_bytes = fast_copy_tree(
            staged_data, data_out, progress, check_cancel, 0.74, 0.21, copy_label
        )
        log(f"Copied {n_copied:,} files ({n_bytes / (1024 * 1024):.1f} MB) -> {data_out}")

    progress(0.95, "Copying Luminous Rabbit binaries...")
    base = app_dir()
    copied = []
    for fname in ("EBOOT.PBP", "LuminousRabbit.exe", "LuminousRabbit"):
        src = base / fname
        if src.is_file() and src.resolve() != (out_dir / fname).resolve():
            shutil.copy2(src, out_dir / fname)
            copied.append(fname)
    # Copy Windows SDL2 runtime DLLs alongside LuminousRabbit.exe if present
    if os.name == "nt":
        for dll in base.glob("*.dll"):
            dst = out_dir / dll.name
            if dll.resolve() != dst.resolve():
                shutil.copy2(dll, dst)
        # Also copy from pc_bin/ subdirectory if bundle separates them
        pc_bin = base / "pc_bin"
        if pc_bin.is_dir():
            for item in pc_bin.iterdir():
                if item.is_file():
                    shutil.copy2(item, out_dir / item.name)
                    if item.name == "LuminousRabbit.exe":
                        copied.append(item.name)

    if copied:
        log("Copied runtime file(s): " + ", ".join(dict.fromkeys(copied)))
    else:
        log("Data folder ready! Place EBOOT.PBP next to data/ to play on PSP / PPSSPP.")

    elapsed = time.monotonic() - t0
    progress(1.0, f"Done in {elapsed:.1f}s! Ready for PSP & PC.")
    log(f"Finished in {elapsed:.1f}s -> {out_dir}")
    return out_dir


def open_folder(path: Path) -> None:
    try:
        if os.name == "nt":
            os.startfile(str(path))  # type: ignore[attr-defined]
        elif platform.system() == "Darwin":
            subprocess.Popen(["open", str(path)])
        else:
            subprocess.Popen(["xdg-open", str(path)])
    except Exception:
        pass


def launch_gui() -> int:
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    root = tk.Tk()
    root.title("Luminous Rabbit Setup — Yosuga no Sora PSP & PC")
    root.geometry("640x548")
    root.resizable(False, False)
    root.configure(bg="#EAF2FF")

    # Sora Summer inspired palette
    BG = "#EAF2FF"
    CARD = "#FFFFFF"
    BORDER = "#B9D1F5"
    HEADER = "#4A84D8"
    ACCENT = "#4A84D8"
    ACCENT_DARK = "#3668B8"
    TEXT = "#2E3A59"
    MUTED = "#657499"
    MINT = "#2D9A73"
    WARN = "#C24F6D"

    style = ttk.Style(root)
    try:
        style.theme_use("clam")
    except Exception:
        pass
    style.configure("Sora.Horizontal.TProgressbar", troughcolor="#DCE8FA", background=ACCENT, thickness=16, borderwidth=0)

    # Top sky banner
    banner = tk.Frame(root, bg=HEADER, height=78)
    banner.pack(fill="x")
    banner.pack_propagate(False)

    logo_img = None
    for cand in (resource_dir() / "logo_120.png", app_dir() / "assets" / "logo_120.png"):
        if cand.is_file():
            try:
                from PIL import Image, ImageTk

                im = Image.open(cand).resize((54, 54), Image.Resampling.LANCZOS)
                logo_img = ImageTk.PhotoImage(im)
                tk.Label(banner, image=logo_img, bg=HEADER).pack(side="left", padx=(20, 12), pady=12)
            except Exception:
                pass
            break

    title_box = tk.Frame(banner, bg=HEADER)
    title_box.pack(side="left", pady=14)
    tk.Label(title_box, text="Luminous Rabbit Setup", font=("Segoe UI", 17, "bold"), fg="#FFFFFF", bg=HEADER).pack(anchor="w")
    tk.Label(title_box, text="Prepare your legal PC copy for PSP, PPSSPP & Windows  ·  18+ / NSFW", font=("Segoe UI", 9), fg="#E6F0FF", bg=HEADER).pack(anchor="w")

    # Main white glass card
    card = tk.Frame(root, bg=CARD, highlightbackground=BORDER, highlightthickness=1)
    card.pack(fill="both", expand=True, padx=18, pady=16)

    game_var = tk.StringVar()
    out_var = tk.StringVar(value=str(Path.home() / "Desktop" / "LuminousRabbit"))
    voices_var = tk.BooleanVar(value=True)
    movies_var = tk.BooleanVar(value=True)
    status_var = tk.StringVar(value="Select your Yosuga no Sora PC folder to begin.")
    game_check_var = tk.StringVar(value="")

    cancel_event = threading.Event()
    busy = {"running": False}

    def update_game_status(*_args) -> None:
        p = Path(game_var.get().strip())
        if not game_var.get().strip():
            game_check_var.set("")
            return
        if not p.is_dir():
            game_check_var.set("Folder not found")
            lbl_check.configure(fg=WARN)
            return
        ok, missing, st = validate_game_dir(p)
        if ok:
            voice_note = " + voice.xp3 found!" if st.get("voice.xp3") else " (voice.xp3 missing)"
            game_check_var.set(f"All required .xp3 archives found{voice_note}")
            lbl_check.configure(fg=MINT)
        else:
            game_check_var.set("Missing: " + ", ".join(missing))
            lbl_check.configure(fg=WARN)

    game_var.trace_add("write", update_game_status)

    def pick_game() -> None:
        d = filedialog.askdirectory(title="Select Yosuga no Sora PC Game Folder")
        if d:
            game_var.set(d)

    def pick_out() -> None:
        d = filedialog.askdirectory(title="Select Output Folder (e.g. E:\\PSP\\GAME\\LuminousRabbit)")
        if d:
            out_var.set(d)

    pad = {"padx": 18}

    tk.Label(card, text="1. PC Game Folder (where data.xp3 & patch.xp3 are located)", font=("Segoe UI", 10, "bold"), fg=TEXT, bg=CARD).pack(anchor="w", pady=(14, 3), **pad)
    row1 = tk.Frame(card, bg=CARD)
    row1.pack(fill="x", **pad)
    tk.Entry(row1, textvariable=game_var, font=("Segoe UI", 9), fg=TEXT, bg="#F6F9FF", relief="solid", bd=1).pack(side="left", fill="x", expand=True, ipady=4)
    tk.Button(row1, text="Browse...", command=pick_game, bg="#DCE8FA", fg=TEXT, relief="flat", padx=12, pady=4, cursor="hand2").pack(side="left", padx=(8, 0))
    lbl_check = tk.Label(card, textvariable=game_check_var, font=("Segoe UI", 8), fg=MUTED, bg=CARD)
    lbl_check.pack(anchor="w", pady=(2, 6), **pad)

    out_check_var = tk.StringVar(value="")

    def update_out_status(*_args) -> None:
        raw = out_var.get().strip()
        if not raw:
            out_check_var.set("")
            return
        if is_removable_drive(Path(raw)):
            out_check_var.set("USB/PSP detected: converts fast on PC first, then copies sequentially (tip: PC folder + SD reader is fastest for 17k voices)")
            lbl_out_hint.configure(fg="#B06B1C")
        else:
            out_check_var.set("Local folder (fastest!) — copy EBOOT.PBP + data/ to ms0:/PSP/GAME/LuminousRabbit/ afterwards")
            lbl_out_hint.configure(fg=MINT)

    out_var.trace_add("write", update_out_status)

    tk.Label(card, text="2. Output Folder (ready for PSP / PPSSPP / PC)", font=("Segoe UI", 10, "bold"), fg=TEXT, bg=CARD).pack(anchor="w", pady=(4, 3), **pad)
    row2 = tk.Frame(card, bg=CARD)
    row2.pack(fill="x", **pad)
    tk.Entry(row2, textvariable=out_var, font=("Segoe UI", 9), fg=TEXT, bg="#F6F9FF", relief="solid", bd=1).pack(side="left", fill="x", expand=True, ipady=4)
    tk.Button(row2, text="Browse...", command=pick_out, bg="#DCE8FA", fg=TEXT, relief="flat", padx=12, pady=4, cursor="hand2").pack(side="left", padx=(8, 0))
    lbl_out_hint = tk.Label(card, textvariable=out_check_var, font=("Segoe UI", 7), fg=MUTED, bg=CARD)
    lbl_out_hint.pack(anchor="w", pady=(2, 2), **pad)
    update_out_status()

    opts = tk.Frame(card, bg=CARD)
    opts.pack(fill="x", pady=(12, 6), **pad)
    tk.Checkbutton(opts, text="Include full voice acting (17,555 lines · ~944 MB)", variable=voices_var, bg=CARD, fg=TEXT, activebackground=CARD, font=("Segoe UI", 9)).pack(anchor="w")
    ffmpeg_note = "ffmpeg detected" if find_ffmpeg() else "optional — requires ffmpeg"
    tk.Checkbutton(opts, text=f"Include opening movies (~29 MB · {ffmpeg_note})", variable=movies_var, bg=CARD, fg=TEXT, activebackground=CARD, font=("Segoe UI", 9)).pack(anchor="w", pady=(2, 0))

    bar = ttk.Progressbar(card, style="Sora.Horizontal.TProgressbar", maximum=100.0, value=0.0)
    bar.pack(fill="x", pady=(10, 4), **pad)
    tk.Label(card, textvariable=status_var, font=("Segoe UI", 9), fg=MUTED, bg=CARD).pack(anchor="w", **pad)

    log_box = tk.Text(card, height=6, font=("Consolas", 8), fg=TEXT, bg="#F6F9FF", relief="solid", bd=1, state="disabled")
    log_box.pack(fill="x", pady=(6, 10), **pad)

    def append_log(msg: str) -> None:
        def _do() -> None:
            log_box.configure(state="normal")
            log_box.insert("end", msg + "\n")
            log_box.see("end")
            log_box.configure(state="disabled")
        root.after(0, _do)

    def set_progress(frac: float, text: str) -> None:
        def _do() -> None:
            bar["value"] = max(0.0, min(100.0, frac * 100.0))
            status_var.set(text)
        root.after(0, _do)

    btn_row = tk.Frame(card, bg=CARD)
    btn_row.pack(fill="x", pady=(2, 12), **pad)

    def open_out() -> None:
        p = Path(out_var.get().strip())
        if p.is_dir():
            open_folder(p)

    def play_pc() -> None:
        p = Path(out_var.get().strip())
        exe = p / ("LuminousRabbit.exe" if os.name == "nt" else "LuminousRabbit")
        if exe.is_file():
            subprocess.Popen([str(exe)], cwd=str(p))

    def start_convert() -> None:
        if busy["running"]:
            cancel_event.set()
            return
        gpath = Path(game_var.get().strip())
        opath = Path(out_var.get().strip())
        if not gpath.is_dir():
            messagebox.showwarning("Luminous Rabbit", "Please select a valid Yosuga no Sora PC folder.")
            return
        ok, missing, _ = validate_game_dir(gpath)
        if not ok:
            messagebox.showerror("Missing Archives", "Could not find:\n" + "\n".join(missing))
            return

        cancel_event.clear()
        busy["running"] = True
        btn_go.configure(text="Cancel", bg=WARN)
        btn_open.configure(state="disabled")
        btn_play.configure(state="disabled")

        def worker() -> None:
            try:
                final_dir = run_conversion(
                    gpath, opath, voices_var.get(), movies_var.get(),
                    set_progress, append_log, cancel_event,
                )
                def on_done() -> None:
                    busy["running"] = False
                    btn_go.configure(text="Convert & Prepare", bg=ACCENT)
                    btn_open.configure(state="normal")
                    exe = final_dir / ("LuminousRabbit.exe" if os.name == "nt" else "LuminousRabbit")
                    if exe.is_file():
                        btn_play.configure(state="normal")
                    messagebox.showinfo(
                        "Luminous Rabbit",
                        f"All done!\n\nOutput ready at:\n{final_dir}\n\n"
                        "Copy EBOOT.PBP + data/ to your PSP (ms0:/PSP/GAME/LuminousRabbit/) "
                        "or click 'Play on PC'!",
                    )
                root.after(0, on_done)
            except Exception as exc:
                def on_err() -> None:
                    busy["running"] = False
                    btn_go.configure(text="Convert & Prepare", bg=ACCENT)
                    status_var.set(f"Error: {exc}")
                    append_log(f"ERROR: {exc}")
                    messagebox.showerror("Conversion Error", str(exc))
                root.after(0, on_err)

        threading.Thread(target=worker, daemon=True).start()

    btn_go = tk.Button(
        btn_row, text="Convert & Prepare", command=start_convert,
        bg=ACCENT, activebackground=ACCENT_DARK, fg="#FFFFFF", activeforeground="#FFFFFF",
        font=("Segoe UI", 10, "bold"), relief="flat", padx=18, pady=7, cursor="hand2",
    )
    btn_go.pack(side="left")

    btn_open = tk.Button(btn_row, text="Open Folder", command=open_out, bg="#DCE8FA", fg=TEXT, font=("Segoe UI", 9), relief="flat", padx=12, pady=7, state="disabled", cursor="hand2")
    btn_open.pack(side="right", padx=(8, 0))

    btn_play = tk.Button(btn_row, text="Play on PC", command=play_pc, bg=MINT, fg="#FFFFFF", font=("Segoe UI", 9, "bold"), relief="flat", padx=12, pady=7, state="disabled", cursor="hand2")
    btn_play.pack(side="right")

    tk.Label(root, text="No game files are included or uploaded  ·  Luminous Rabbit is open-source (MIT)", font=("Segoe UI", 8), fg=MUTED, bg=BG).pack(pady=(0, 8))

    root.mainloop()
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Luminous Rabbit GUI/CLI Setup Tool")
    parser.add_argument("--cli", action="store_true", help="Run without GUI")
    parser.add_argument("--game-dir", type=Path, help="Path to Yosuga no Sora PC copy")
    parser.add_argument("--out", type=Path, help="Destination folder (e.g. PSP/GAME/LuminousRabbit)")
    parser.add_argument("--no-voices", action="store_true", help="Skip voice.xp3 extraction")
    parser.add_argument("--no-movies", action="store_true", help="Skip opening movie conversion")
    args = parser.parse_args()

    if args.cli:
        if not args.game_dir or not args.out:
            raise SystemExit("--cli requires --game-dir and --out")
        run_conversion(
            args.game_dir,
            args.out,
            include_voices=not args.no_voices,
            include_movies=not args.no_movies,
            progress=lambda f, s: print(f"[{int(f*100):3d}%] {s}", flush=True),
            log=lambda m: print(f"  {m}", flush=True),
        )
        return 0

    return launch_gui()


if __name__ == "__main__":
    raise SystemExit(main())
