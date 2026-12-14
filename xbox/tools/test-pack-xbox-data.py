#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Synthetic bytes only; exercise the actual packer's CLI and unpack independently."""
import hashlib
import os
from pathlib import Path
import random
import runpy
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

SCRIPT = Path(__file__).resolve().with_name("pack-xbox-data.py")
PACK = runpy.run_path(str(SCRIPT))
N = 131072
RAW = bytes([0, 7, 255, 251, 0, 1, 1, 253]) * (N // 8)


def header(kind, n):
    return bytes([kind]) + n.to_bytes(3, "little")


def fixture(raw=RAW, codec=0, format_=7, levels=0):
    # Tex3DS dimensions: 512x256, format L8; one 12-byte subtexture entry.
    return bytes((1, 0, 6 | (5 << 3), format_, levels)) + bytes(12) + header(codec, len(raw)) + raw


def inspect(raw, blob, original):
    magic, off, w, h, fmt, n, hi, crc, digest = struct.unpack_from("<4s7I32s", blob)
    assert (off, w, h, fmt, n, hi) == (64, 512, 256, 7, len(raw), max(raw))
    assert digest == hashlib.sha256(original).digest()
    if magic == b"SCZ1":
        size, check = struct.unpack_from("<II", blob, 64)
        assert check == zlib.crc32(blob[72:])
        td = zlib.decompress(blob[72:])
        assert len(td) == size
    else:
        assert magic == b"SCX1"
        td = blob[64:]
    assert crc == zlib.crc32(td)
    t, length, count, shift, width, unique, ids, data, end, flags = struct.unpack_from("<4sIIHHIIIII", td)
    assert (t, length, count, end, flags) == (b"TD01", len(raw), len(raw) >> shift, len(td), 0)
    assert ids == 36 and data == ids + count * width
    assert data + (unique << shift) == end
    output = bytearray()
    for i in range(ids, data, width):
        j = int.from_bytes(td[i:i + width], "little")
        assert j < unique
        start = data + (j << shift)
        output.extend(td[start:start + (1 << shift)])
    assert output == raw
    return magic


class PackTests(unittest.TestCase):
    def test_codec_matrix(self):
        cases = (
            (header(0, 4) + b"ABCD", b"ABCD"),
            (bytes((128, 4, 0, 0, 0, 0, 0, 0)) + b"ABCD", b"ABCD"),
            (header(0x10, 4) + b"\x40A\x00\x00", b"AAAA"),
            (header(0x11, 4) + b"\x40A\x20\x00", b"AAAA"),
            (header(0x11, 18) + b"\x40A\x00\x00\x00", b"A" * 18),
            (header(0x11, 274) + b"\x40A\x10\x00\x00\x00", b"A" * 274),
            (header(0x11, 3) + b"\x40A\x20\x00", b"AAA"),
            (header(0x30, 6) + b"\x82A\x00B", b"AAAAAB"),
            (header(0x28, 4) + b"\x01\xc0AB\x00\x00\x00\x50", b"ABAB"),
            (header(0x24, 2) + b"\x01\xc0\x03\x08\x00\x00\x00\x50", b"\x83\x83"),
        )
        for stream, expected in cases:
            with self.subTest(mode=stream[0], expected=expected[:10]):
                self.assertEqual(PACK["decompress_t3x"](stream, len(expected)), expected)
                with self.assertRaises(ValueError):
                    PACK["decompress_t3x"](stream[:-1], len(expected))
        with self.assertRaises(ValueError):
            PACK["decompress_t3x"](header(0x10, 4) + b"\x80\x00\x00", 4)

    def run_packer(self, source, output, fmt, succeed=True):
        p = subprocess.run([sys.executable, str(SCRIPT), str(source), str(output), "--format", fmt],
                           capture_output=True, text=True)
        self.assertEqual(p.returncode, 0 if succeed else 2, (p.stdout, p.stderr))
        return p

    def test_cli(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            origin = root / "TMN3DS"
            for d in ("anim", "stage", "level", "sound", "empty"):
                (origin / d).mkdir(parents=True)
            sources = {
                "anim/fixture.t3x": fixture(),
                "stage/fixture.t3x": fixture(),
                "anim/random.t3x": fixture(random.Random(482692).randbytes(N)),
                "level/mask.t3x": fixture(),
                "anim/rgba.t3x": fixture(format_=2),
                "anim/mip.t3x": fixture(levels=1),
                "anim/tiny.t3x": bytes((0, 0, 0, 7, 0, 0, 64, 0, 0)) + bytes(64),
                "sound/control.bnk": b"not a texture",
            }
            for name, raw in sources.items():
                (origin / name).write_bytes(raw)
            for mode, expected in (("scx1", b"SCX1"), ("scz1", b"SCZ1")):
                out = root / mode
                self.run_packer(origin, out, mode)
                self.assertTrue((out / "empty").is_dir())
                for name, raw in sources.items():
                    self.assertEqual((origin / name).read_bytes(), raw)
                    content = (out / name).read_bytes()
                    if name.endswith("/fixture.t3x"):
                        self.assertEqual(inspect(RAW, content, raw), expected)
                    else:
                        self.assertEqual(content, raw, name)
                self.run_packer(origin, out, mode, False)
                reject = root / "reject"
                self.run_packer(out, reject, mode, False)
                self.assertFalse(reject.exists())
            inside = origin / "never-created"
            self.run_packer(origin, inside, "scx1", False)
            self.assertFalse(inside.exists())
            # Eligible but malformed input must not leave a partial output directory.
            (origin / "anim" / "fixture.t3x").write_bytes(fixture()[:-1])
            self.run_packer(origin, root / "malformed", "scx1", False)
            self.assertFalse((root / "malformed").exists())
            if os.name != "nt":
                (origin / "stage" / "link").symlink_to("../sound/control.bnk")
                self.run_packer(origin, root / "symlink", "scx1", False)
                self.assertFalse((root / "symlink").exists())


if __name__ == "__main__":
    unittest.main()
