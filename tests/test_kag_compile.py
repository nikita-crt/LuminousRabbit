"""Unit tests for the KAG -> LRVN compiler."""

from __future__ import annotations

import struct
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import kag_compile


class TestKagCompile(unittest.TestCase):
    def test_parse_attrs_handles_quoted_and_bare_values(self) -> None:
        attrs = kag_compile.parse_attrs('storage="bg01" time=300 loop=true')
        self.assertEqual(attrs["storage"], "bg01")
        self.assertEqual(attrs["time"], "300")
        self.assertEqual(attrs["loop"], "true")

    def test_encode_lrvn_roundtrip(self) -> None:
        st = kag_compile.StringTable()
        ops = [(1, [st.add("Speaker"), st.add("vo_01"), st.add("Hello.")])]
        blob = kag_compile.encode_lrvn(ops, st)
        magic, ver, op_count, _ = struct.unpack_from("<4sIII", blob, 0)
        self.assertEqual(magic, b"LRVN")
        self.assertEqual(ver, 1)
        self.assertEqual(op_count, 1)


if __name__ == "__main__":
    unittest.main()
