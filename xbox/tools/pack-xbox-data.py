#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Produce Xbox-only data from an unmodified TMN3DS Data Builder output."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import stat
import struct
import sys
import zlib

SCX = struct.Struct("<4s7I32s")
TD = struct.Struct("<4sIIHHIIIII")


def require(ok, detail):
    if not ok:
        raise ValueError(detail)


def decompress_t3x(src, size):
    """Mirror the bounded Xbox Tex3DS decoder; preserve raw swizzled indices."""
    require(len(src) >= 4, "truncated compression header")
    mode = src[0] & 127
    head = 8 if src[0] & 128 else 4
    require(len(src) >= head and int.from_bytes(src[1:head], "little") == size,
            "T3X compressed size disagrees with dimensions")
    cursor = head
    raw = bytearray()

    def take(n):
        nonlocal cursor
        require(n <= len(src) - cursor, "truncated compressed stream")
        v = src[cursor:cursor + n]
        cursor += n
        return v

    def word():
        return take(1)[0]

    if mode == 0:
        return take(size)
    if mode == 0x30:
        while len(raw) < size:
            flag = word()
            count = (flag & 127) + (3 if flag & 128 else 1)
            require(count <= size - len(raw), "RLE exceeds output")
            raw.extend(take(1) * count if flag & 128 else take(count))
    elif mode in (0x10, 0x11):
        while len(raw) < size:
            flags = word()
            for bit in range(7, -1, -1):
                if len(raw) == size:
                    break
                if not flags & (1 << bit):
                    raw.extend(take(1))
                    continue
                a, b = take(2)
                high = a >> 4
                if mode == 0x10:
                    count, distance = high + 3, ((a & 15) << 8) + b + 1
                    require(count <= size - len(raw), "LZ10 exceeds output")
                elif high == 0:
                    count = ((a & 15) << 4 | b >> 4) + 0x11
                    distance = ((b & 15) << 8) + word() + 1
                elif high == 1:
                    c, d = take(2)
                    count = ((a & 15) << 12 | b << 4 | c >> 4) + 0x111
                    distance = ((c & 15) << 8) + d + 1
                else:
                    count, distance = high + 1, ((a & 15) << 8) + b + 1
                # Pinned lz11Decode clips a final overlapping token at end.
                count = min(count, size - len(raw))
                require(distance <= len(raw), "LZ references unwritten output")
                copy = raw[-distance:]
                raw.extend((copy * ((count + distance - 1) // distance))[:count])
    elif mode in (0x24, 0x28):
        cursor, node, low = head, 1, None
        n = (word() + 1) * 2
        cursor = head
        tree = take(n)
        while len(raw) < size:
            w = int.from_bytes(take(4), "little")
            for i in range(31, -1, -1):
                descriptor, direction = tree[node], (w >> i) & 1
                node = (node & ~1) + 2 * ((descriptor & 63) + 1) + direction
                require(node < len(tree), "invalid Huffman node")
                if descriptor & (128 >> direction):
                    v, node = tree[node], 1
                    if mode == 0x28:
                        raw.append(v)
                    else:
                        require(v < 16, "invalid Huffman nibble")
                        if low is None:
                            low = v
                        else:
                            raw.append(low | v << 4)
                            low = None
                    if len(raw) == size:
                        break
    else:
        raise ValueError(f"unsupported Tex3DS compression 0x{mode:02x}")
    return bytes(raw)


def dictionary(raw):
    """Use the v25 TD01 selection rule, including stable ties and 32-byte sizing."""
    best = None
    for shift in range(3, 10):
        span = 1 << shift
        count = len(raw) // span
        if count > 131072 or count * span != len(raw):
            continue
        codes, chunks, ordered = [], {}, []
        for i in range(0, len(raw), span):
            chunk = raw[i:i + span]
            idx = chunks.get(chunk)
            if idx is None:
                idx = len(chunks)
                if idx == 65536:
                    break
                chunks[chunk] = idx
                ordered.append(chunk)
            codes.append(idx)
        else:
            width = 1 if len(chunks) <= 256 else 2
            data_at = TD.size + width * count
            size = data_at + len(chunks) * span
            aligned = (size + 31) & ~31
            if len(raw) - aligned < max(256, len(raw) // 8) or (best and aligned >= best[0]):
                continue
            indices = bytes(codes) if width == 1 else struct.pack(f"<{count}H", *codes)
            payload = (TD.pack(b"TD01", len(raw), count, shift, width, len(chunks),
                               TD.size, data_at, size, 0) + indices + b"".join(ordered))
            best = aligned, payload
    return best[1] if best else None


def cook(src, outer):
    require(not src.startswith((b"SCX1", b"SCZ1")), "input must be unmodified Data Builder output")
    require(len(src) >= 5, "truncated T3X header")
    if src[2] & 0xc0 or src[3] != 7 or src[4]:
        return src
    w, h = (8 << (src[2] & 7)), (8 << ((src[2] >> 3) & 7))
    size = w * h
    if size < 131072:
        return src
    offset = 5 + 12 * int.from_bytes(src[:2], "little")
    raw = decompress_t3x(src[offset:], size)
    payload = dictionary(raw)
    if payload is None:
        return src
    header = SCX.pack(b"SCX1", SCX.size, w, h, 7, size, max(raw),
                      zlib.crc32(payload), hashlib.sha256(src).digest())
    packed = header + payload
    require(len(packed) < size, "SCX1 must be smaller than the original resident data")
    if outer:
        transport = zlib.compress(payload, 1)
        envelope = b"SCZ1" + header[4:] + struct.pack("<II", len(payload), zlib.crc32(transport)) + transport
        if len(envelope) < len(packed):
            require(zlib.decompress(envelope[72:]) == payload, "outer roundtrip mismatch")
            return envelope
    return packed


def build(input_path, output_path, outer):
    source = input_path.resolve(strict=True)
    require(source.is_dir(), "input must be the Data Builder output directory")
    dest = output_path.absolute()
    require(not dest.exists() and not dest.is_symlink(), "output must not exist")
    dest = dest.resolve()
    require(not dest.is_relative_to(source) and not source.is_relative_to(dest),
            "input and output must be separate directories")
    sources, dirs, names = [], [], set()
    for base, folders, files in os.walk(source, followlinks=False,
                                        onerror=lambda e: (_ for _ in ()).throw(e)):
        for name in sorted(folders + files):
            path = Path(base) / name
            rel = path.relative_to(source)
            key = rel.as_posix().casefold()
            require(key not in names, f"case-insensitive path collision: {rel}")
            names.add(key)
            mode = path.lstat().st_mode
            if stat.S_ISDIR(mode):
                dirs.append(rel)
            elif stat.S_ISREG(mode):
                sources.append(rel)
            else:
                raise ValueError(f"links and special files are unsupported: {rel}")
    require(sources, "empty input directory")
    dest.mkdir()  # exclusive; never replace a pre-existing output
    counts = {"SCX1": 0, "SCZ1": 0, "copied": 0}
    try:
        for rel in sorted(dirs, key=lambda p: (len(p.parts), p)):
            (dest / rel).mkdir()
        for rel in sorted(sources):
            src, dst = source / rel, dest / rel
            if rel.suffix.casefold() == ".t3x":
                with src.open("rb") as stream:
                    require(stream.read(4) not in (b"SCX1", b"SCZ1"),
                            f"already-packed input: {rel}")
                if rel.parts[0] in ("anim", "stage"):
                    data = src.read_bytes()
                    try:
                        packed = cook(data, outer)
                    except ValueError as e:
                        raise ValueError(f"{rel}: {e}") from e
                    if packed is not data:
                        dst.write_bytes(packed)
                        counts[packed[:4].decode("ascii")] += 1
                        continue
            shutil.copyfile(src, dst)
            counts["copied"] += 1
    except BaseException:
        shutil.rmtree(dest)
        raise
    return counts


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("input", type=Path, help="original Data Builder TMN3DS directory")
    p.add_argument("output", type=Path, help="fresh Xbox-only directory (parent must exist)")
    p.add_argument("--format", choices=("scx1", "scz1"), default="scx1",
                   help="scz1 opts into DEFLATE and may still emit SCX1 per file")
    a = p.parse_args()
    try:
        result = build(a.input, a.output, a.format == "scz1")
    except (OSError, ValueError) as e:
        print(f"pack-xbox-data: {e}", file=sys.stderr)
        return 2
    print(", ".join(f"{n} {key}" for key, n in result.items()))
    return 0


if __name__ == "__main__":
    sys.exit(main())
