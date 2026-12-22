#!/usr/bin/env python3
"""Optional movie extractor/converter for Luminous Rabbit (PSP 480x272).

Extracts sphere.mpg and yosuga.mpg from your local parts.xp3 archive and converts
them into compact MJPEG frame sequences + Ogg Vorbis audio inside data/movies/<name>/
so the PSP homebrew can play them with pure SDL2 (no external hardware decoder needed).

Usage:
    python3 tools/convert_movies.py \
        --game-dir "/mnt/BIG_GAMES/ROMS/Yosuga no Sora/Yosuga no Sora" \
        --out /mnt/BIG_GAMES/YosugaNoSoraPSP-work/psp_data/movies
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
import tempfile
from pathlib import Path


def _hidden_subprocess_kwargs() -> dict:
    """Prevent flashing CMD windows when run from a Windows --windowed GUI."""
    if os.name == "nt":
        si = subprocess.STARTUPINFO()
        si.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        si.wShowWindow = 0  # SW_HIDE
        return {"creationflags": 0x08000000, "startupinfo": si}  # CREATE_NO_WINDOW
    return {}

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pack_movie
import xp3_extract


def convert_one(src_mpg: Path, dest_dir: Path, fps: int) -> None:
    dest_dir.mkdir(parents=True, exist_ok=True)
    frames_dir = dest_dir / "frames"
    frames_dir.mkdir(parents=True, exist_ok=True)
    audio_ogg = dest_dir / "audio.ogg"

    subprocess.run(
        [
            "ffmpeg", "-y", "-i", str(src_mpg),
            "-vf", f"fps={fps},scale=480:272:force_original_aspect_ratio=decrease,pad=480:272:(ow-iw)/2:(oh-ih)/2",
            "-q:v", "6",
            str(frames_dir / "%05d.jpg"),
        ],
        check=True,
        **_hidden_subprocess_kwargs(),
    )
    subprocess.run(
        ["ffmpeg", "-y", "-i", str(src_mpg), "-vn", "-ar", "44100", "-ac", "2", "-c:a", "libvorbis", "-q:a", "4", str(audio_ogg)],
        check=True,
        **_hidden_subprocess_kwargs(),
    )
    frame_count = len(list(frames_dir.glob("*.jpg")))
    (dest_dir / "meta.txt").write_text(f"fps={fps}\nframes={frame_count}\n", encoding="utf-8")
    lrmv_path = dest_dir / "video.lrmv"
    if frame_count > 0:
        try:
            pack_movie.pack_frames_to_lrmv(frames_dir, lrmv_path, fps=fps, width=320, height=180)
        except Exception as exc:
            print(f"Warning: LRMV pack skipped ({exc}); keeping JPEG frames.")
    print(f"Converted {src_mpg.name} -> {dest_dir} ({frame_count} frames @ {fps} fps)")


def main() -> int:
    parser = argparse.ArgumentParser(description="Convert Yosuga no Sora openings for PSP SDL2 playback.")
    parser.add_argument("--game-dir", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--fps", type=int, default=15)
    parser.add_argument("--only", nargs="*", default=["sphere", "yosuga"])
    args = parser.parse_args()

    parts_p = args.game_dir / "parts.xp3"
    if not parts_p.is_file():
        raise SystemExit(f"Missing {parts_p}")

    wanted = {w.lower() for w in args.only}
    with tempfile.TemporaryDirectory() as tmp:
        with parts_p.open("rb") as fp:
            for entry in xp3_extract.open_xp3(parts_p):
                p = Path(entry.name)
                if p.suffix.lower() not in (".mpg", ".mpeg"):
                    continue
                if p.stem.lower() not in wanted:
                    continue
                tmp_mpg = Path(tmp) / p.name
                tmp_mpg.write_bytes(xp3_extract.read_entry(fp, entry))
                convert_one(tmp_mpg, args.out / p.stem.lower(), args.fps)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
