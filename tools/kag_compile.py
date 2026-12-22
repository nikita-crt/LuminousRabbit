#!/usr/bin/env python3
"""Compile Yosuga no Sora KAG (.ks) scripts into compact binary LRVN files for PSP.

Merges patch/ overrides over data/scenario/ (matching KiriKiri 2 precedence) and
emits a compact instruction stream plus a scenario index into an external work
directory outside the git repository.

Binary format (LRVN v1, little-endian):
  Header: b"LRVN" + u32 version(1) + u32 op_count + u32 string_table_bytes
  Ops:    repeated { u8 opcode, u8 argc, u16 reserved, argc * u32 string_id }
  StrTab: u32 count + repeated { u16 byte_len, utf-8 bytes }

Usage:
    python3 tools/kag_compile.py --work /mnt/BIG_GAMES/YosugaNoSoraPSP-work
"""

from __future__ import annotations

import argparse
import re
import struct
from pathlib import Path
from typing import Dict, List, Tuple

OP_TEXT = 1       # args: [speaker, voice, line]
OP_HITRET = 2     # args: [id]
OP_CG = 3         # args: [file]
OP_CHAR = 4       # args: [file, x, y, order]
OP_CLEAR_CHAR = 5 # args: [id]
OP_UPDATE = 6     # args: [time, rule]
OP_BGM = 7        # args: [file, fade]
OP_STOP_BGM = 8   # args: [fade]
OP_SE = 9         # args: [file, fade]
OP_STOP_SE = 10   # args: []
OP_BLACKOUT = 11  # args: [time]
OP_CHANGE = 12    # args: [target]
OP_WAIT = 13      # args: [time]
OP_EYECATCH = 14  # args: [type]
OP_HIDE = 15      # args: []

ATTR_RE = re.compile(r'([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(?:"([^"]*)"|\'([^\']*)\'|([^\s]+))')


def read_text(path: Path) -> str:
    raw = path.read_bytes()
    if raw.startswith(b"\xff\xfe"):
        return raw.decode("utf-16le", errors="replace").lstrip("\ufeff")
    if raw.startswith(b"\xef\xbb\xbf"):
        return raw.decode("utf-8-sig", errors="replace")
    return raw.decode("cp932", errors="replace")


def parse_attrs(rest: str) -> Dict[str, str]:
    out: Dict[str, str] = {}
    for m in ATTR_RE.finditer(rest):
        key = m.group(1).lower()
        val = m.group(2) if m.group(2) is not None else (m.group(3) if m.group(3) is not None else m.group(4))
        out[key] = val
    return out


class StringTable:
    def __init__(self) -> None:
        self._ids: Dict[str, int] = {}
        self.items: List[str] = []

    def add(self, s: str) -> int:
        idx = self._ids.get(s)
        if idx is None:
            idx = len(self.items)
            self._ids[s] = idx
            self.items.append(s)
        return idx


def compile_script(text: str) -> Tuple[List[Tuple[int, List[int]]], StringTable]:
    strings = StringTable()
    ops: List[Tuple[int, List[int]]] = []
    cur_speaker = ""
    cur_voice = ""
    buf: List[str] = []

    def flush_text() -> None:
        nonlocal cur_speaker, cur_voice, buf
        if not buf:
            return
        line = " ".join(s.strip() for s in buf if s.strip())
        if line:
            ops.append((OP_TEXT, [strings.add(cur_speaker), strings.add(cur_voice), strings.add(line)]))
        buf.clear()

    for raw_line in text.splitlines():
        s = raw_line.strip()
        if not s or s.startswith(";") or s.startswith("*"):
            continue
        if s.startswith("@"):
            parts = s[1:].split(None, 1)
            tag = parts[0]
            attrs = parse_attrs(parts[1] if len(parts) > 1 else "")
            low = tag.lower()
            if low == "talk":
                flush_text()
                cur_speaker = attrs.get("name", "")
                cur_voice = attrs.get("voice", "")
            elif low == "hitret":
                flush_text()
                ops.append((OP_HITRET, [strings.add(attrs.get("id", ""))]))
                cur_speaker = ""
                cur_voice = ""
            elif low == "cg":
                ops.append((OP_CG, [strings.add(attrs.get("file", ""))]))
            elif low == "char":
                ops.append((OP_CHAR, [
                    strings.add(attrs.get("file", "")),
                    strings.add(attrs.get("x", "0")),
                    strings.add(attrs.get("y", "0")),
                    strings.add(attrs.get("order", "0")),
                ]))
            elif low == "clearchar":
                ops.append((OP_CLEAR_CHAR, [strings.add(attrs.get("id", ""))]))
            elif low == "update":
                ops.append((OP_UPDATE, [strings.add(attrs.get("time", "0")), strings.add(attrs.get("rule", ""))]))
            elif low == "playbgm":
                ops.append((OP_BGM, [strings.add(attrs.get("file", "")), strings.add(attrs.get("fade", "0"))]))
            elif low == "stopbgm":
                ops.append((OP_STOP_BGM, [strings.add(attrs.get("fade", "0"))]))
            elif low == "playse":
                ops.append((OP_SE, [strings.add(attrs.get("file", "")), strings.add(attrs.get("fade", "0"))]))
            elif low == "stopse":
                ops.append((OP_STOP_SE, []))
            elif low == "blackout":
                ops.append((OP_BLACKOUT, [strings.add(attrs.get("time", "0"))]))
            elif low == "change":
                ops.append((OP_CHANGE, [strings.add(attrs.get("target", ""))]))
            elif low == "wait":
                ops.append((OP_WAIT, [strings.add(attrs.get("time", "0"))]))
            elif low == "eyecatch":
                ops.append((OP_EYECATCH, [strings.add(attrs.get("type", ""))]))
            elif low == "hide":
                ops.append((OP_HIDE, []))
        else:
            # Strip inline KAG bracket commands like [r] or [np] for clean text lines.
            cleaned = re.sub(r"\[[^\]]*\]", "", s).strip()
            if cleaned:
                buf.append(cleaned)

    flush_text()
    return ops, strings


def encode_lrvn(ops: List[Tuple[int, List[int]]], strings: StringTable) -> bytes:
    stab = bytearray()
    stab += struct.pack("<I", len(strings.items))
    for item in strings.items:
        b = item.encode("utf-8", errors="replace")
        if len(b) > 65535:
            b = b[:65535]
        stab += struct.pack("<H", len(b)) + b

    out = bytearray()
    out += struct.pack("<4sIII", b"LRVN", 1, len(ops), len(stab))
    for opcode, args in ops:
        out += struct.pack("<BBH", opcode, len(args), 0)
        for a in args:
            out += struct.pack("<I", a)
    out += stab
    return bytes(out)


def main() -> int:
    parser = argparse.ArgumentParser(description="Compile local KAG .ks scripts into LRVN bytecode.")
    parser.add_argument("--work", type=Path, required=True, help="Work folder containing data/ and patch/")
    args = parser.parse_args()

    sources: Dict[str, Path] = {}
    data_scen = args.work / "data" / "scenario"
    if data_scen.is_dir():
        for p in sorted(data_scen.glob("*.ks")):
            sources[p.name.lower()] = p
    patch_dir = args.work / "patch"
    if patch_dir.is_dir():
        for p in sorted(patch_dir.glob("*.ks")):
            sources[p.name.lower()] = p  # patch overrides data/scenario

    if not sources:
        raise SystemExit(f"No .ks scripts found under {args.work}")

    out_dir = args.work / "compiled" / "scripts"
    out_dir.mkdir(parents=True, exist_ok=True)

    total_ops = 0
    total_text = 0
    total_bytes = 0
    index_lines = ["name\tops\ttext_lines\tbytes\tsource"]
    for name in sorted(sources):
        src = sources[name]
        ops, strings = compile_script(read_text(src))
        blob = encode_lrvn(ops, strings)
        stem = src.stem
        (out_dir / f"{stem}.lrvn").write_bytes(blob)
        text_count = sum(1 for op, _ in ops if op == OP_TEXT)
        total_ops += len(ops)
        total_text += text_count
        total_bytes += len(blob)
        origin = "patch" if patch_dir in src.parents else "data"
        index_lines.append(f"{stem}\t{len(ops)}\t{text_count}\t{len(blob)}\t{origin}")

    (out_dir / "index.tsv").write_text("\n".join(index_lines) + "\n", encoding="utf-8")
    print(f"Compiled {len(sources)} scripts -> {out_dir}")
    print(f"  total ops={total_ops}, text_lines={total_text}, size={total_bytes / 1048576:.2f} MB")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
