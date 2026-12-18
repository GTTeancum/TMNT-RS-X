"""Private fixed-camera render inputs for the exact native opening runtime."""
import argparse
import json
import math
from pathlib import Path
import struct
import sys

from recover_combat import get_many, read_anim
from recover_idle import ASSETS, crop_rgba, read_zxnb_entries
from recover_stage_backdrop import recover
from replay_opening_runtime import HERO, BUG, generate


def exact_clips(data, continuation, guard):
    authored = json.loads(data.read_text())["authored"]
    wall, combat = authored["wall_bug"], authored["combat"]
    if continuation:
        drops=authored["continuation"]["drop_bugs"]
        for key in ("4", "6"):
            motion=drops[key]["animations"]
            if motion["fall"]!="Fall" or motion["land"]!=wall["land_clip"]:
                raise ValueError("drop motion does not alias the authored wall fall/land art")
    base=(
        ("spider", "Idle"), ("spider", combat["heroes"]["Spider-Man"]["light"]["motion"]),
        ("spider", "Hitstun"),
        ("bug", "Idle"), ("bug", combat["bug_template_representative_light"]["motion"]),
        ("bug", "Hitstun"),
        ("bug", wall["pre_spawn_clip"]), ("bug", wall["post_spawn_clip"]),
        ("bug", "Jump"), ("bug", "Jumpapex"), ("bug", "Fall"), ("bug", wall["land_clip"]),
        ("bug", "Kd"), ("bug", "Kdfall"), ("bug", "Downbounce"), ("bug", wall["ko_clip"]),
    )
    return base + (("bug", "Block"),) * bool(guard)


def art(archive, config, out, continuation, guard):
    specs = exact_clips(config, continuation, guard)
    blob = get_many(archive, [HERO, BUG])
    motion = {kind: read_anim(blob[entry]) for kind, entry in (("spider", HERO), ("bug", BUG))}
    textures = read_zxnb_entries(archive, {v for kind in motion for v in ASSETS[kind][:2] if v})
    w, h, ground = recover(archive)
    if (w, h) != (480, 270):
        raise ValueError("unexpected Stage01 ground sample")
    out.write(struct.pack("<4s3H", b"MOA1", len(specs), w, h))
    out.write(ground)
    pixels = 0
    logical = 0
    for kind, name in specs:
        atlas, palette, _ = ASSETS[kind]
        animations, (_, _, _, atlas_names) = motion[kind]
        frames = animations[name]["frames"]
        if not 1 <= len(frames) <= 64:
            raise ValueError(f"empty or excessive clip {kind}:{name}")
        out.write(struct.pack("<H", len(frames)))
        for a in frames:
            texture_id = a["texture_id"]
            if texture_id >= len(atlas_names) or not atlas.endswith(("/" + atlas_names[texture_id].split("\\")[-1] + ".zxnb").encode()):
                raise ValueError(f"unverified atlas selection {kind}:{name}:{texture_id}")
            w, h, rgba = crop_rgba(textures[atlas], a["atlas_rect"], textures.get(palette), 0)
            x, y = a["draw_offset"]
            if not (0 < w <= 256 and 0 < h <= 256 and math.isfinite(x) and math.isfinite(y)
                    and x.is_integer() and y.is_integer() and -256 <= x <= 256 and -256 <= y <= 256):
                raise ValueError(f"invalid frame or fractional pivot: {kind}:{name}:{x},{y}")
            pixels += w*h
            logical += 1
            if pixels > 2_000_000:
                raise ValueError("private art limit")
            out.write(struct.pack("<HHhhf", w, h, int(x), int(y), a["duration_s"]))
            out.write(rgba)
    print(f"Packed {logical} original logical frames across {len(specs)} exact clips and fixed Stage01 Ground01.", file=sys.stderr)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode", choices=["config", "art"])
    p.add_argument("archive", type=Path)
    p.add_argument("configuration", type=Path)
    p.add_argument("--continuation", dest="continue_to_row6", action="store_true")
    p.add_argument("--guard-demo", action="store_true")
    a = p.parse_args()
    if a.guard_demo and a.continue_to_row6:
        p.error("use one fixture mode at a time")
    if not 0 < a.configuration.stat().st_size <= 65536:
        raise ValueError("invalid private configuration size")
    if a.mode == "config":
        exact_clips(a.configuration,a.continue_to_row6,a.guard_demo)
        a.inject_mismatch = False
        a.enemy_first = False
        a.force_ko_watchdog = False
        print(generate(a))
    else:
        art(a.archive,a.configuration,sys.stdout.buffer,a.continue_to_row6,a.guard_demo)


if __name__ == "__main__":
    main()
