"""Render an offline contact sheet from owned data and the C-driven trace.

This is a private proof fixture, not a screenshot of retail or Xbox play.
Keep output outside Git worktrees and do not share recovered game art.
"""
import argparse
import json
import os
from pathlib import Path
import sys

from PIL import Image, ImageDraw
from recover_idle import ASSETS, crop_rgba, read_zxnb_entries


def render(args):
    out = args.out.resolve()
    if any(((p / ".git").is_file() or (p / ".git" / "HEAD").is_file()) for p in (out.parent, *out.parent.parents)):
        raise ValueError("output must be private and outside a Git worktree")
    if out.exists():
        raise FileExistsError("refusing to overwrite a preview")
    if max(args.trace.stat().st_size, args.fixture.stat().st_size) > 1024 * 1024:
        raise ValueError("fixture or trace exceeds the safety limit")
    data = json.loads(args.fixture.read_text())
    trace = json.loads(args.trace.read_text())
    names = ("ready", "hit", "same attack suppressed", "reserve in control")
    selected = [next(r for r in trace if r["event"] == event) for event in names]
    if [(r["hero"], r["bug_hp"]) for r in selected] != [
        ("spider", 100), ("spider", 80), ("spider", 80), ("cap", 80)
    ]:
        raise ValueError("unexpected trace result")
    wanted = {path for atlas, palette, _ in ASSETS.values()
              for path in (atlas, palette) if path is not None}
    textures = read_zxnb_entries(args.archive, wanted)
    sheet = Image.new("RGBA", (640, 384), (19, 23, 32, 255))

    def draw_actor(panel, actor, clip, frame_index, x, y):
        atlas, palette, _ = ASSETS[actor]
        f = data[actor]["animations"][clip]["frames"][frame_index]
        if f["texture_id"] != 0:
            raise ValueError("fixture renderer only handles base texture slot zero")
        row = data[actor]["atlas"]["palette_names"].index("Default") if palette else 0
        w, h, rgba = crop_rgba(textures[atlas], f["atlas_rect"],
                              textures[palette] if palette else None, row)
        sprite = Image.frombytes("RGBA", (w, h), rgba)
        if not sprite.getbbox():
            raise ValueError("empty rendered sprite")
        dx, dy = f["draw_offset"]
        panel.alpha_composite(sprite, (int(x + dx), int(y + dy)))

    for i, row in enumerate(selected):
        panel = Image.new("RGBA", (320, 192), (23, 28, 43, 255))
        draw = ImageDraw.Draw(panel)
        draw.rectangle((0, 125, 319, 166), fill=(35, 43, 59))
        draw.line((0, 125, 319, 125), fill=(78, 93, 119))
        draw_actor(panel, "bug", row["bug_clip"], 0, row["bug_x"], row["bug_y"])
        draw_actor(panel, row["hero"], row["hero_clip"], row["hero_frame"],
                   row["hero_x"], row["hero_y"])
        # The ordinary equal-depth draw submits the synchronized shield
        # after Cap's body. Both crops use their own authored offsets.
        if row["hero"] == "cap" and row["hero_clip"] == "Idle":
            draw_actor(panel, "cap", "IdleShield", row["hero_frame"],
                       row["hero_x"], row["hero_y"])
        draw.text((10, 7), f"Host recovery fixture | tick {row['tick']}", fill=(210, 220, 240))
        draw.text((10, 142), row["event"], fill=(255, 235, 144))
        draw.text((10, 171), f"{row['hero']} HP {row['hero_hp']} | Bug HP {row['bug_hp']}",
                  fill=(224, 234, 250))
        sheet.alpha_composite(panel, ((i % 2) * 320, (i // 2) * 192))

    fd = os.open(out, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "wb") as fp:
        sheet.save(fp, format="PNG")
    print("PASS: rendered four private checkpoints from the native host trace.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ("archive", "fixture", "trace", "out"):
        p.add_argument(key, type=Path)
    try:
        render(p.parse_args())
    except (OSError, TypeError, ValueError, KeyError, IndexError, StopIteration) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
