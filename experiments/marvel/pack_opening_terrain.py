"""Build a bounded New York collision sidecar from an owned MCI archive."""

import argparse
import os
from pathlib import Path
import struct

from recover_combat import Reader, ParseError, get_many

ENTRY = b"/Level/Playfield/Level01/Level01.zpbn"
CELL = 8
X, Y, COLS, ROWS = 320, 720, 61, 12
FULL_COLS = 66
KO_COLS = 80
ROUTE_COLS = 110
HEADER = struct.Struct("<4s6H")

# Collision masks verified in this revision's ParisEngine FieldRVA:
# authored tile 4 is FLOOR (0x100), authored tile 5 WALL (0x80).
# No roof exists in this crop. Unknown/reserved geometry must fail closed.
TAGS = {0: 0, 4: 1, 5: 2}


def build(data, *, full_block=False, ko_corridor=False, next_route=False):
    if sum((full_block, ko_corridor, next_route)) > 1:
        raise ParseError("choose one explicit extended terrain profile")
    if next_route:
        cols, magic = ROUTE_COLS, b"MVQ4"
    elif ko_corridor:
        cols, magic = KO_COLS, b"MVQ3"
    elif full_block:
        cols, magic = FULL_COLS, b"MVQ2"
    else:
        cols, magic = COLS, b"MVQ1"
    r = Reader(data)
    r.expect("Paris.Engine.Graphics.Playfield.PlayfieldReadWriter")
    if (r.u32(), r.flag(), r.flag(), r.unpack("<h")) != (3, False, True, 3):
        raise ParseError("unsupported Level01 playfield header")
    r.expect("Paris.Engine.Graphics.Playfield.TileLayer+TileLayerReadWriter")
    if (r.str(), r.flag(), *(r.unpack("<h") for _ in range(4))) != (
        "Collision", True, 3, 0, CELL, CELL
    ):
        raise ParseError("unsupported explicit Collision TileLayer")
    if (r.str(), r.str(), r.flag(), r.unpack("<Q"), r.str()) != (
        "", "Editor\\collisionkit", False, 0, "Background"
    ):
        raise ParseError("unexpected Level01 collision layer metadata")
    w, h, encoding = r.unpack("<h"), r.unpack("<h"), r.unpack("<B")
    if (w, h, encoding) != (702, 102, 0):
        raise ParseError("unexpected Level01 tile geometry/encoding")
    raw = r.take(w * h * 2)
    cells = bytearray()
    for y in range(Y // CELL, Y // CELL + ROWS):
        for x in range(X // CELL, X // CELL + cols):
            at = 2 * (y * w + x)
            tile, effect = raw[at], raw[at + 1]
            if effect or tile not in TAGS:
                raise ParseError(f"unsupported tile/effect {tile}/{effect} at row {y}, col {x}")
            cells.append(TAGS[tile])
    # A flat adapter is allowed to stand only on this verified authored shape.
    if cells != b"\x02" * cols + b"\x01" * (cols * (ROWS - 1)):
        raise ParseError("collision area differs from the verified flat New York corridor")
    return HEADER.pack(magic, X, Y, cols, ROWS, CELL, 0) + cells


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("archive", type=Path, help="owner-supplied game archive")
    ap.add_argument("private_sidecar", type=Path, help="new output path, outside the repo")
    profile = ap.add_mutually_exclusive_group()
    profile.add_argument("--full-block", action="store_true", help="select the validated 66x12 MVQ2 crop")
    profile.add_argument("--ko-corridor", action="store_true", help="select the validated 80x12 MVQ3 crop")
    profile.add_argument("--next-route", action="store_true", help="select the validated 110x12 MVQ4 route crop")
    args = ap.parse_args()
    try:
        parent = args.private_sidecar.parent.resolve(strict=True)
        if any((q / ".git").is_file() or (q / ".git" / "HEAD").is_file()
               for q in (parent, *parent.parents)):
            raise ValueError("output must stay outside Git worktrees")
        result = build(get_many(args.archive, [ENTRY])[ENTRY],
                       full_block=args.full_block, ko_corridor=args.ko_corridor, next_route=args.next_route)
        fd = os.open(parent / args.private_sidecar.name, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, "wb") as f:
            f.write(result)
    except (OSError, ValueError) as err:
        ap.exit(1, f"MVQ: {err}\n")
    print(f"Wrote {len(result)} bytes to a private collision sidecar.")


if __name__ == "__main__":
    main()
