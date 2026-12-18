"""Build private, data-only sidecars for the original-Xbox encounter fixture.

Stage the output under a private staging root, not a Git checkout. The two
files are matched inputs; no game bytes go into the executable.
"""
import argparse
import json
import math
import os
from pathlib import Path
import struct
import sys

from PIL import Image
from recover_combat import get_many
from recover_idle import ASSETS, crop_rgba, read_zxnb_entries
from replay_ground_swap import clean_swap_settings
from recover_stage_backdrop import SCENE, first_camera
from replay_ground_walk import movement_settings


def save_new(path, data):
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
    with os.fdopen(fd, "wb") as f:
        f.write(data)


def pack(archive, fixture_path, out, walk=False, walk_visuals=False):
    target = out.resolve(strict=True)
    if not target.is_dir() or any(
        (p / ".git").is_file() or (p / ".git" / "HEAD").is_file()
        for p in (target, *target.parents)
    ):
        raise ValueError("output must be a private existing directory outside a Git worktree")
    sprite_file, scene_file = target / "frames.mvf", target / "encounter.mvc"
    walk_file = target / "walk.mvw"
    anim_file = target / "walk_anim.mva"
    if any(p.exists() or p.is_symlink() for p in (sprite_file, scene_file, walk_file, anim_file)):
        raise FileExistsError("refusing to overwrite a sidecar")
    if not 0 < fixture_path.stat().st_size <= 1024 * 1024:
        raise ValueError("invalid combat fixture size")
    data = json.loads(fixture_path.read_text())
    key = b"/Global/GameSettings.zpbn"
    config = clean_swap_settings(get_many(archive, [key])[key])
    wanted = {p for atlas, palette, _ in ASSETS.values()
              for p in (atlas, palette) if p is not None}
    textures = read_zxnb_entries(archive, wanted)

    def layer(actor, clip, idx):
        a, pal, _ = ASSETS[actor]
        info = data[actor]
        f = info["animations"][clip]["frames"][idx]
        if f["texture_id"] != 0:
            raise ValueError("fixture expects base texture slot zero")
        row = info["atlas"]["palette_names"].index("Default") if pal else 0
        w, h, rgba = crop_rgba(textures[a], f["atlas_rect"], textures[pal] if pal else None, row)
        x, y = map(int, f["draw_offset"])
        return x, y, Image.frombytes("RGBA", (w, h), rgba)

    def page(layers):
        x = min(a for a, _, _ in layers)
        y = min(b for _, b, _ in layers)
        w = max(a + img.width for a, _, img in layers) - x
        h = max(b + img.height for _, b, img in layers) - y
        if not (0 < w <= 160 and 0 < h <= 160):
            raise ValueError("sprite exceeds viewer bounds")
        canvas = Image.new("RGBA", (w, h))
        for a, b, image in layers:
            canvas.alpha_composite(image, (a-x, b-y))
        rgba = canvas.tobytes()
        alpha = set(rgba[3::4])
        if not alpha <= {0, 255} or 255 not in alpha:
            raise ValueError("unsupported sprite alpha")
        return struct.pack("<HHhh", w, h, x, y) + rgba

    spider, bug = data["spider"], data["bug"]
    attack = spider["attack"]
    clip = attack["normal"]["start"]
    frames = spider["animations"][clip]["frames"]
    if not 0 < len(frames) <= 28:
        raise ValueError("clip exceeds the viewer page limit")
    live = [rect for f in frames for rect, _ in f["attack_boxes"]]
    if len(live) != 1:
        raise ValueError("expected one authored strike rectangle")
    hurt = bug["animations"]["Idle"]["frames"][0]["hurt_boxes"][0][0]
    victim_x = 146 + live[0][0] + live[0][2] - hurt[0] - 16
    pages = [page([layer("spider", "Idle", 0)])]
    pages.extend(page([layer("spider", clip, i)]) for i in range(len(frames)))
    pages.append(page([layer("bug", "Idle", 0)]))
    pages.append(page([layer("bug", "Hitstun", 0)]))
    pages.append(page([layer("cap", "Idle", 0), layer("cap", "IdleShield", 0)]))
    visual = None
    if walk_visuals:
        if not walk:
            raise ValueError("walk visuals require authored motion settings")
        lengths, durations = [], []
        for hero in ("spider", "cap"):
            for name in ("Walkstart", "Walk"):
                clip_frames = data[hero]["animations"][name]["frames"]
                if not 0 < len(clip_frames) <= 8:
                    raise ValueError("walking sequence outside viewer bounds")
                lengths.append(len(clip_frames))
                for i, frame in enumerate(clip_frames):
                    dt = frame["duration_s"]
                    if not math.isfinite(dt) or not 0 < dt <= 4:
                        raise ValueError("invalid authored locomotion duration")
                    art = [layer(hero, name, i)]
                    if hero == "cap":
                        shield = data[hero]["animations"][name+"Shield"]["frames"]
                        if len(shield) != len(clip_frames) or shield[i]["duration_s"] != dt:
                            raise ValueError("shield overlay not synchronized")
                        art.append(layer(hero, name+"Shield", i))
                    pages.append(page(art))
                    durations.append(dt)
        if len(pages) > 32:
            raise ValueError("walking sprites exceed the sidecar page cap")
        visual = struct.pack("<4s4H", b"MVA1", *lengths) + b"".join(
            struct.pack("<f", dt) for dt in durations
        )
    sprites = struct.pack("<4sHH", b"MVF1", len(pages), 0) + b"".join(pages)
    meta = struct.pack("<4sHH6i6fi", b"MVC1", len(frames), int(walk_visuals),
                       victim_x, 123, *hurt, *attack["depth"], *bug["attack"]["depth"],
                       attack["base_damage"], config["input_buffer_s"], config["energy_cost"])
    for f in frames:
        dt = f["duration_s"]
        if not math.isfinite(dt) or dt <= 0:
            raise ValueError("invalid authored frame duration")
        boxes = f["attack_boxes"]
        rect = boxes[0][0] if boxes else (0, 0, 0, 0)
        meta += struct.pack("<f4iI", dt, *rect, int(bool(boxes)))
    movement = None
    if walk:
        heroes, anchors = movement_settings(archive)
        cx, cy, cz = first_camera(get_many(archive, [SCENE])[SCENE])
        hx, hy, hz = anchors["PlayerSpawner"]["position"]
        ex, ey, ez = anchors["BugTrooperMelee_001"]["position"]
        if any((cz, hz, ez)) or hy != ey:
            raise ValueError("movement fixture expects same-lane ground actors")
        movement = struct.pack("<4sHH4i4f", b"MVW1", 1, 0,
            int(hx-cx), int(hy-cy), int(ex-cx), int(ey-cy),
            heroes[0]["speed"], heroes[1]["speed"],
            heroes[0]["acceleration"], heroes[1]["acceleration"])
    written = []
    try:
        for path, blob in [(sprite_file, sprites), (scene_file, meta), (walk_file, movement), (anim_file, visual)]:
            if blob is not None:
                save_new(path, blob)
                written.append(path)
    except OSError:
        for path in written:
            path.unlink()
        raise
    print(f"PASS: private matched encounter sidecars, {len(pages)} sprite pages.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ("archive", "fixture", "out"):
        p.add_argument(key, type=Path)
    p.add_argument("--walk", action="store_true", help="also recover authored neutral walk input")
    p.add_argument("--walk-visuals", action="store_true", help="add recovered walk-start and loop sprite pages")
    a = p.parse_args()
    try:
        pack(a.archive, a.fixture, a.out, a.walk, a.walk_visuals)
    except (OSError, EOFError, ValueError, IndexError, KeyError, TypeError, struct.error) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
