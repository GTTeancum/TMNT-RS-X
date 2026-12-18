"""Private fixed-camera render inputs for the exact native opening runtime."""
import argparse
import json
import math
import re
from pathlib import Path
import struct
import sys

from recover_combat import get_many, read_anim
from recover_idle import ASSETS, crop_rgba, read_zxnb_entries
from recover_stage_backdrop import recover
from replay_opening_runtime import HERO, BUG, generate
from pack_opening_terrain import ENTRY, build as terrain_build


def exact_clips(data, continuation, guard, full):
    authored = json.loads(data.read_text())["authored"]
    wall, combat = authored["wall_bug"], authored["combat"]
    if continuation or full:
        drops=authored["continuation"]["drop_bugs"]
        for key in ("4", "6"):
            motion=drops[key]["animations"]
            if motion["fall"]!="Fall" or motion["land"]!=wall["land_clip"]:
                raise ValueError("drop motion does not alias the authored wall fall/land art")
    if full:
        late=authored["full_block"]["actors_by_row"]
        expected={"fall":"Fall","idle":"Idle","jump_apex":"Jumpapex","jump_up":"Jump",
                  "kd":"Kd","kd_bounce":"Downbounce","kd_fall":"Kdfall",
                  "ko":wall["ko_clip"],"land":wall["land_clip"]}
        for row in ("2","4","6","8","12","13"):
            foe=late[row]
            if foe["animation_set"]!=r"Animations\Enemies\Bug\BugRank01" or any(
                foe["animations"].get(k)!=v for k,v in expected.items()):
                raise ValueError(f"row {row} does not share the verified BugRank01 clip set")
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


def art(archive, config, out, continuation, guard, full):
    specs = exact_clips(config, continuation, guard, full)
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


TERRAIN_DECL = re.compile(r"^static const unsigned char private_terrain\[\]=\{([0-9,]+)\};$", re.M)


def configuration_parts(args):
    # Reuse the existing authored-stat config generator; the generated collision
    # declaration is deliberately removed from host and target source.
    source = generate(args)
    matches = list(TERRAIN_DECL.finditer(source))
    if len(matches) != 1:
        raise ValueError("expected one bounded private terrain array in generated config")
    m = matches[0]
    if args.full_block:
        terrain = bytes(map(int, m.group(1).split(",")))
        magic, size, cols = b"MVQ3", 976, 80
    elif args.wide_terrain:
        terrain = terrain_build(get_many(args.archive, [ENTRY])[ENTRY], full_block=True)
        magic, size, cols = b"MVQ2", 808, 66
    else:
        terrain = bytes(map(int, m.group(1).split(",")))
        magic, size, cols = b"MVQ1", 748, 61
    if len(terrain) != size or struct.unpack_from("<4s6H", terrain) != (magic,320,720,cols,12,8,0):
        raise ValueError("generated collision crop has unexpected dimensions/version")
    header = (source[:m.start()] + source[m.end():] +
              f"enum {{ opening_terrain_cols = {cols} }};\n")
    return header, terrain


def stage_configuration(args):
    root = args.stage_dir.resolve(strict=True)
    # Some sandbox parents have an empty read-only .git mount. It is not
    # a worktree. Reject Git directory markers, linked worktree files,
    # and bare repositories, not unrelated folders named .git or HEAD.
    if any((q / ".git" / "HEAD").is_file() or (q / ".git").is_file() or
           ((q / "HEAD").is_file() and (q / "objects").is_dir() and (q / "refs").is_dir())
           for q in (root, *root.parents)):
        raise ValueError("stage directory must be outside Git worktrees")
    if root.stat().st_mode & 0o077:
        raise ValueError("stage directory must be owner-private")
    header, terrain = configuration_parts(args)
    with (root / "opening_private_config.inc").open("x") as f:
        f.write(header)
    with (root / "opening.mvq").open("xb") as f:
        f.write(terrain)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("mode", choices=["config", "art", "stage-config"])
    p.add_argument("archive", type=Path)
    p.add_argument("configuration", type=Path)
    mode=p.add_mutually_exclusive_group()
    mode.add_argument("--continuation", dest="continue_to_row6", action="store_true")
    mode.add_argument("--guard-demo", action="store_true")
    mode.add_argument("--full-block", action="store_true", help="full actor progression; requires MVQ3")
    p.add_argument("--wide-terrain", action="store_true", help="stage the 66-column MVQ2 crop")
    p.add_argument("--stage-dir", type=Path)
    a = p.parse_args()
    if (a.mode=="stage-config") != (a.stage_dir is not None):
        p.error("--stage-dir is required for stage-config only")
    if a.wide_terrain and a.mode!="stage-config":
        p.error("--wide-terrain applies to external stage-config only")
    if a.full_block and a.wide_terrain:
        p.error("--full-block implies MVQ3, not the 66-column --wide-terrain profile")
    if not 0 < a.configuration.stat().st_size <= 65536:
        raise ValueError("invalid private configuration size")
    if a.mode in ("config","stage-config"):
        exact_clips(a.configuration,a.continue_to_row6,a.guard_demo,a.full_block)
        a.inject_mismatch = False
        a.enemy_first = False
        a.force_ko_watchdog = False
        if a.mode=="config":
            print(generate(a))
        else:
            stage_configuration(a)
    else:
        art(a.archive,a.configuration,sys.stdout.buffer,a.continue_to_row6,a.guard_demo,a.full_block)


if __name__ == "__main__":
    main()
