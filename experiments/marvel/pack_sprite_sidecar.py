"""Pack a small private MVF1 sprite sheet for the isolated Xbox viewer.

Inputs: owned PC archive and private combat fixture JSON. The writer
refuses existing outputs and Git worktrees. Keep the result private.
"""
import argparse
import json
import os
from pathlib import Path
import struct
import sys

from PIL import Image
from recover_idle import ASSETS, crop_rgba, read_zxnb_entries


def pack(archive, fixture, output):
    # Check both the spelled path and its target. Never follow a symlink
    # into a checkout and never overwrite a user's working fixture.
    if output.is_symlink() or output.exists():
        raise FileExistsError("refusing to replace an existing sidecar")
    out = output.resolve()
    if any(((p / ".git").is_file() or (p / ".git" / "HEAD").is_file())
           for p in (out.parent, *out.parent.parents)):
        raise ValueError("output must be outside a Git worktree")
    if not 0 < fixture.stat().st_size <= 1024 * 1024:
        raise ValueError("invalid private combat fixture size")
    data = json.loads(fixture.read_text())
    wanted = {p for atlas, palette, _ in ASSETS.values()
              for p in (atlas, palette) if p is not None}
    textures = read_zxnb_entries(archive, wanted)

    def layer(actor, clip, frame):
        atlas, palette, _ = ASSETS[actor]
        obj = data[actor]
        f = obj["animations"][clip]["frames"][frame]
        if f["texture_id"] != 0:
            raise ValueError("sidecar uses the base texture only")
        row = obj["atlas"]["palette_names"].index("Default") if palette else 0
        w, h, raw = crop_rgba(textures[atlas], f["atlas_rect"],
                             textures[palette] if palette else None, row)
        x, y = map(int, f["draw_offset"])
        return x, y, Image.frombytes("RGBA", (w, h), raw)

    def compose(layers):
        x = min(a for a, _, _ in layers)
        y = min(b for _, b, _ in layers)
        w = max(a + img.width for a, _, img in layers) - x
        h = max(b + img.height for _, b, img in layers) - y
        if not (0 < w <= 160 and 0 < h <= 160):
            raise ValueError("sprite page exceeds the viewer limits")
        dst = Image.new("RGBA", (w, h))
        for a, b, img in layers:
            dst.alpha_composite(img, (a-x, b-y))
        rgba = dst.tobytes()
        alpha = set(rgba[3::4])
        if not alpha <= {0, 255} or 255 not in alpha:
            raise ValueError("viewer expects a nonempty binary-alpha sprite")
        return struct.pack("<HHhh", w, h, x, y) + rgba

    attack = data["spider"]["attack"]["normal"]["start"]
    frames = data["spider"]["animations"][attack]["frames"]
    strike = [i for i, f in enumerate(frames) if f["attack_boxes"]]
    if len(strike) != 1:
        raise ValueError("fixture did not recover one Spider strike frame")
    pages = [
        compose([layer("spider", "Idle", 0)]),
        compose([layer("spider", attack, strike[0])]),
        compose([layer("bug", "Hitstun", 0)]),
        compose([layer("cap", "Idle", 0), layer("cap", "IdleShield", 0)]),
    ]
    with os.fdopen(os.open(out, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "wb") as f:
        f.write(struct.pack("<4sHH", b"MVF1", len(pages), 0))
        for record in pages:
            f.write(record)
    print("PASS: packed four private read-only viewer pages.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "fixture", "output"):
        p.add_argument(name, type=Path)
    a = p.parse_args()
    try:
        pack(a.archive, a.fixture, a.output)
    except (OSError, ValueError, KeyError, IndexError, TypeError, struct.error) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
