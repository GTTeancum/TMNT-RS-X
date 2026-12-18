"""Recover four private, first-idle PNG layers from the owned PC game archive.

Usage: python3 recover_idle.py OWNED.7z PRIVATE_COMBAT_FIXTURE.json
       python3 recover_idle.py OWNED.7z PRIVATE_COMBAT_FIXTURE.json --out PRIVATE_DIR
Without --out this validates in memory, printing metadata and digests only.
Do not commit the combat fixture, PNGs, or any other extracted game data.
"""
import argparse
import ctypes as C
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import sys
import zlib

# Bounded archive and XNB conventions shared with the combat extractor.
from recover_combat import I, L, S, V, Reader, sig

ASSETS = {
    "spider": (
        b"/Content/Animations/Players/Spiderman/SpidermanTexture.zxnb",
        b"/Content/Animations/Players/Spiderman/SpidermanPalette.zxnb",
        ["Idle"],
    ),
    "cap": (
        b"/Content/Animations/Players/CaptainAmerica/CaptainAmericaTexture.zxnb",
        b"/Content/Animations/Players/CaptainAmerica/CaptainAmericaPalette.zxnb",
        ["Idle", "IdleShield"],
    ),
    "bug": (
        b"/Content/Animations/Enemies/Bug/BugTextureRank01.zxnb",
        None,
        ["Idle"],
    ),
}
MAX_COMPRESSED = 4 * 1024 * 1024
MAX_TEXTURE = 20 * 1024 * 1024
PNG_SIG = b"\x89PNG\r\n\x1a\n"


def read_zxnb_entries(archive, wanted):
    if not archive.is_file():
        raise FileNotFoundError(archive)
    found = {}
    a = sig("archive_read_new", V)()
    if not a:
        raise OSError("could not allocate 7z decoder")
    free = sig("archive_read_free", I, V)
    error = sig("archive_error_string", S, V)

    def checked(value):
        if value < 0:
            raise OSError(error(a))
        return value

    try:
        checked(sig("archive_read_support_filter_all", I, V)(a))
        checked(sig("archive_read_support_format_7zip", I, V)(a))
        checked(sig("archive_read_open_filename", I, V, S, L)(a, bytes(archive), 1 << 18))
        header = sig("archive_read_next_header", I, V, C.POINTER(V))
        pathname = sig("archive_entry_pathname", S, V)
        size = sig("archive_entry_size", C.c_int64, V)
        read = sig("archive_read_data", C.c_ssize_t, V, V, L)
        entry = V()
        while checked(header(a, C.byref(entry))) != 1:
            name = pathname(entry) or b""
            key = next((item for item in wanted - found.keys() if name.endswith(item)), None)
            if key is None:
                continue
            n = size(entry)
            if not 0 < n <= MAX_COMPRESSED:
                raise ValueError(f"invalid compressed size: {key!r}")
            buf = C.create_string_buffer(n)
            pos = 0
            while pos < n:
                got = checked(read(a, C.byref(buf, pos), n - pos))
                if not got:
                    raise EOFError(f"short texture entry: {key!r}")
                pos += got
            decoder = zlib.decompressobj(-15)
            raw = decoder.decompress(buf.raw, MAX_TEXTURE)
            if not decoder.eof or decoder.unused_data:
                raise ValueError(f"invalid or overlarge raw DEFLATE stream: {key!r}")
            found[key] = parse_texture(raw)
            if len(found) == len(wanted):
                return found
        raise FileNotFoundError(f"missing texture entries: {sorted(wanted - found.keys())!r}")
    finally:
        free(a)


def parse_texture(raw):
    r = Reader(raw)
    if bytes(r.take(6)) != b"XNBw\x05\x01" or r.u32() != len(raw):
        raise ValueError("expected the Windows v5 Color XNB header")
    if r.unpack("<B") != 1:
        raise ValueError("expected one XNB reader")
    r.expect("Microsoft.Xna.Framework.Content.Texture2DReader")
    if r.u32() != 0 or r.unpack("<B") != 0 or r.unpack("<B") != 1:
        raise ValueError("unexpected XNB texture reader layout")
    fmt, width, height, levels, n = (r.u32() for _ in range(5))
    if fmt != 0 or levels != 1 or not (width and height) or n != width * height * 4:
        raise ValueError("expected one nonempty little-endian RGBA8 surface")
    pixels = bytes(r.take(n))
    if r.pos != len(raw):
        raise ValueError("unexpected trailing XNB data")
    return width, height, pixels


def crop_rgba(texture, rect, palette, row):
    tw, th, texels = texture
    x, y, w, h = rect
    if not (0 <= x < tw and 0 <= y < th and 0 < w <= tw - x and 0 < h <= th - y):
        raise ValueError(f"frame outside atlas: {rect!r}")
    crop = b"".join(texels[4 * (tw * j + x):4 * (tw * j + x + w)] for j in range(y, y + h))
    if palette is None:
        return w, h, crop
    pw, ph, colors = palette
    if pw != 256 or not 0 <= row < ph:
        raise ValueError("invalid indexed palette or row")
    lut = tuple(colors[4 * (pw * row + i):4 * (pw * row + i + 1)] for i in range(pw))
    # This asset set is sampled at texel centers with an identity tint.
    # Atlas R is a byte index; palette alpha, not atlas alpha, supplies coverage.
    return w, h, b"".join(lut[i] for i in crop[::4])


def png_chunk(kind, payload):
    return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload))


def encode_png(w, h, rgba):
    rows = b"".join(b"\0" + rgba[i * w * 4:(i + 1) * w * 4] for i in range(h))
    header = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    data = zlib.compress(rows)
    if zlib.decompress(data) != rows:
        raise ValueError("PNG scanline roundtrip failed")
    return PNG_SIG + png_chunk(b"IHDR", header) + png_chunk(b"IDAT", data) + png_chunk(b"IEND", b"")


def recover(args):
    if not 0 < args.fixture.stat().st_size <= 1024 * 1024:
        raise ValueError("missing or overlarge private combat fixture")
    fixture = json.loads(args.fixture.read_text())
    wanted = {path for atlas, palette, _ in ASSETS.values() for path in (atlas, palette) if path is not None}
    textures = read_zxnb_entries(args.archive, wanted)
    previews = {}
    for actor, (atlas, palette, clips) in ASSETS.items():
        f = fixture[actor]
        metadata = f["atlas"]
        if metadata["base_texture_count"] != 1 or len(metadata["textures"]) != 1:
            raise ValueError("unexpected atlas-layer layout")
        if atlas.rsplit(b"/", 1)[1] != (metadata["textures"][0] + ".zxnb").encode("utf-8"):
            raise ValueError("unexpected atlas binding in fixture")
        palette_data = None
        if palette is not None:
            wanted_palette = metadata["palette_file"].replace("\\", "/") + ".zxnb"
            if not palette.endswith(("/" + wanted_palette).encode("utf-8")):
                raise ValueError("unexpected palette binding in fixture")
            palette_data = textures[palette]
            row = metadata["palette_names"].index("Default")
            if len(metadata["palette_names"]) != palette_data[1]:
                raise ValueError("palette row count disagrees with metadata")
        else:
            if metadata["palette_file"]:
                raise ValueError("direct-color actor unexpectedly has a palette binding")
            row = 0
        for clip in clips:
            frame = f["animations"][clip]["frames"][0]
            if frame["texture_id"] != 0:
                raise ValueError("unexpected first-frame texture slot")
            w, h, rgba = crop_rgba(textures[atlas], frame["atlas_rect"], palette_data, row)
            alpha = rgba[3::4]
            visible = sum(a == 255 for a in alpha)
            transparent = sum(a == 0 for a in alpha)
            if not (visible and transparent and visible + transparent == w * h):
                raise ValueError("unexpected first-frame alpha coverage for selected asset")
            name = f"{actor}_{clip.lower()}_000.png"
            previews[name] = encode_png(w, h, rgba)
            print(f"{name}: {w}x{h}, draw offset {frame['draw_offset']}, "
                  f"{visible} opaque/{transparent} transparent, RGBA sha256 {sha256(rgba).hexdigest()}")
    if args.out is not None:
        out = args.out.resolve(strict=True)
        if not out.is_dir() or any(((p / ".git").is_file() or (p / ".git" / "HEAD").is_file()) for p in (out, *out.parents)):
            raise ValueError("--out must be a private existing directory outside a Git checkout")
        if any((out / name).exists() for name in previews):
            raise FileExistsError("refusing to replace an existing preview")
        for name, data in previews.items():
            fd = os.open(out / name, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
            with os.fdopen(fd, "wb") as f:
                f.write(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("fixture", type=Path)
    parser.add_argument("--out", type=Path)
    try:
        recover(parser.parse_args())
    except (OSError, TypeError, ValueError, KeyError, IndexError, struct.error, zlib.error) as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
