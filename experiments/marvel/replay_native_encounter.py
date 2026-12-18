"""Drive recovered attack and swap data through one native C fixture.

This consumes an owned archive and a private recovered combat fixture.
Actions and placement are controlled, not recorded retail input.
"""
import argparse
import ctypes as C
import json
import os
from pathlib import Path
import sys

from recover_combat import ParseError, get_many
from replay_ground_swap import clean_swap_settings
from replay_ground_walk import movement_settings
from recover_stage_backdrop import SCENE, first_camera


class Frame(C.Structure):
    _fields_ = [("duration", C.c_float)] + [
        (n, C.c_int32) for n in ("x", "y", "width", "height")
    ] + [("has_attack", C.c_bool)]


class Config(C.Structure):
    _fields_ = [(n, C.c_int32) for n in (
        "victim_x", "victim_y", "hurt_x", "hurt_y", "hurt_w", "hurt_h"
    )] + [(n, C.c_float) for n in (
        "attacker_depth_min", "attacker_depth_max", "victim_depth_min",
        "victim_depth_max", "neutral_damage", "swap_buffer"
    )] + [("swap_cost", C.c_int32)]


class WalkConfig(C.Structure):
    _fields_ = [(n, C.c_int32) for n in ("start_x", "start_y", "victim_x", "victim_y")] + [
        ("speed", C.c_float * 2), ("acceleration", C.c_float * 2)
    ]


class Witness(C.Structure):
    _fields_ = [("active_hero", C.c_uint), ("attack_frame", C.c_size_t)] + [
        (n, C.c_int32) for n in ("hero_hp", "hero_energy", "hero_ammo", "victim_hp", "damage")
    ] + [(n, C.c_bool) for n in ("attacking", "duplicate", "swapped")]


def run(archive, fixture, native, mismatch=False, with_walk=False, trace_path=None):
    if not 0 < fixture.stat().st_size <= 1024 * 1024:
        raise ParseError("invalid or oversized private fixture")
    data = json.loads(fixture.read_text())
    settings_key = b"/Global/GameSettings.zpbn"
    settings = clean_swap_settings(get_many(archive, [settings_key])[settings_key])
    spider, bug = data["spider"], data["bug"]
    attack = spider["attack"]
    frames = spider["animations"][attack["normal"]["start"]]["frames"]
    boxes = [b[0] for f in frames for b in f["attack_boxes"]]
    if len(boxes) != 1 or not 0 < len(frames) <= 32:
        raise ParseError("expected a bounded clip with one active rectangle")
    a = []
    for f in frames:
        rect = f["attack_boxes"][0][0] if f["attack_boxes"] else (0, 0, 0, 0)
        a.append(Frame(f["duration_s"], *rect, bool(f["attack_boxes"])))
    hurt = bug["animations"]["Idle"]["frames"][0]["hurt_boxes"][0][0]
    # Controlled fixture positions and neutral modifiers, not a retail run.
    target_x = 146 + boxes[0][0] + boxes[0][2] - hurt[0] - 16
    cfg = Config(target_x, 123, *hurt, *attack["depth"], *bug["attack"]["depth"],
                 attack["base_damage"], settings["input_buffer_s"], settings["energy_cost"])
    lib = C.CDLL(str(native.resolve()))
    create = lib.marvel_first_encounter_create
    create.argtypes = [Config, C.POINTER(Frame), C.c_size_t]
    create.restype = C.c_void_p
    destroy = lib.marvel_first_encounter_destroy
    destroy.argtypes = [C.c_void_p]
    destroy.restype = None
    tick = lib.marvel_first_encounter_tick
    tick.argtypes = [C.c_void_p, C.c_float] + [C.c_bool]*4 + [C.POINTER(Witness)]
    tick.restype = C.c_bool

    f = create(cfg, (Frame*len(a))(*a), len(a))
    if not f:
        raise ParseError("native scene refused fixture")
    hits, dup, ticks = [], 0, 0
    samples = []
    xyz = {"y": 123, "bug_x": target_x, "bug_y": 123}
    get_x = lib.marvel_first_encounter_actor_x
    get_x.argtypes = [C.c_void_p]
    get_x.restype = C.c_float

    def sample(w, event):
        samples.append(dict(tick=ticks, hero=("spider", "cap")[w.active_hero],
            hero_x=get_x(f), hero_y=xyz["y"], hero_hp=w.hero_hp,
            hero_ammo=w.hero_ammo, hero_energy=w.hero_energy,
            hero_clip=attack["normal"]["start"] if w.attacking else "Idle",
            hero_frame=w.attack_frame, bug_clip="Hitstun" if w.victim_hp < 100 else "Idle",
            bug_x=xyz["bug_x"], bug_y=xyz["bug_y"], bug_hp=w.victim_hp, event=event))


    def run_tick(edge=False, pressed=False, held=False, released=False):
        nonlocal ticks, dup
        w = Witness()
        if not tick(f, 1/60, edge, pressed, held, released, C.byref(w)):
            raise ParseError("native scene failed to tick")
        ticks += 1
        if w.damage:
            hits.append(w.damage)
        dup += w.duplicate
        if w.damage:
            sample(w, "hit")
        return w

    try:
        if with_walk:
            config, anchors = movement_settings(archive)
            cx, cy, _ = first_camera(get_many(archive, [SCENE])[SCENE])
            hx, hy, _ = anchors["PlayerSpawner"]["position"]
            bx, by, _ = anchors["BugTrooperMelee_001"]["position"]
            speeds = (C.c_float*2)(*(v["speed"] for v in config))
            accel = (C.c_float*2)(*(v["acceleration"] for v in config))
            ecfg = WalkConfig(int(hx-cx), int(hy-cy), int(bx-cx), int(by-cy), speeds, accel)
            enable = lib.marvel_first_encounter_enable_walk
            enable.argtypes = [C.c_void_p, WalkConfig]
            enable.restype = C.c_bool
            advance = lib.marvel_first_encounter_walk
            advance.argtypes = [C.c_void_p, C.c_int, C.c_float]
            advance.restype = C.c_bool
            if not enable(f, ecfg) or get_x(f) != ecfg.start_x:
                raise ParseError("native scene rejected authored spawn placement")
            xyz.update(y=ecfg.start_y, bug_x=ecfg.victim_x, bug_y=ecfg.victim_y)
            sample(run_tick(), "ready")
            reach = ecfg.victim_x + hurt[0] - boxes[0][0] - boxes[0][2] + 1
            x, v, walk_ticks = float(ecfg.start_x), 0.0, 0
            for direction in (1, 0):
                for _ in range(240):
                    if (direction and x >= reach) or (not direction and not v):
                        break
                    v = min(speeds[0], v + accel[0]/60) if direction else max(0, v-accel[0]/60)
                    x += v / 60
                    if not advance(f, direction, 1/60) or abs(get_x(f) - x) > 0.002:
                        raise ParseError("native walk did not match fixture reference")
                    if run_tick().damage:
                        raise ParseError("walk produced damage before attack")
                    walk_ticks += 1
                else:
                    raise ParseError("did not complete walk or braking")
            if not reach <= get_x(f) < ecfg.victim_x:
                raise ParseError("stopped outside the requested attack range")
            sample(run_tick(), "walk ended")
            print(f"PASS: walked from authored spawn and braked in range ({walk_ticks} ticks).")
        ready = run_tick()
        if ready.active_hero != 0:
            raise ParseError("wrong opening hero")
        if not with_walk:
            sample(ready, "ready")
        if not run_tick(edge=True).attacking:
            raise ParseError("attack edge failed")
        for _ in range(240):
            w = run_tick()
            if not w.attacking:
                break
        else:
            raise ParseError("attack did not finish")
        if w.victim_hp != 80 or hits != [20 if not mismatch else 21] or dup != 1:
            raise ParseError("expected one neutral hit and a suppressed repeat")
        w = run_tick(pressed=True, held=True)
        if w.active_hero != 0 or w.swapped or (w.hero_hp, w.hero_ammo) != (51, 2):
            raise ParseError("press changed control or persistent values")
        w = run_tick(released=True)
        if w.active_hero != 1 or not w.swapped or (w.hero_hp,w.hero_energy,w.hero_ammo) != (93,0,9):
            raise ParseError("release failed to preserve reserve slot")
        sample(w, "reserve in control")
        if w.victim_hp != 80 or hits != [20] or dup != 1:
            raise ParseError("handoff changed combat state")
    finally:
        destroy(f)
    if trace_path is not None:
        if trace_path.is_symlink() or trace_path.exists():
            raise ParseError("refusing to overwrite a private trace")
        out = trace_path.resolve()
        if any((d / ".git").is_file() or (d / ".git" / "HEAD").is_file()
               for d in (out.parent, *out.parent.parents)):
            raise ParseError("trace must remain outside a Git worktree")
        with os.fdopen(os.open(out, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600), "w") as fp:
            json.dump(samples, fp, indent=2)
    print(f"PASS: {ticks} ticks through one native fixture, one hit, one repeat suppressed and one swap.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ("archive", "fixture", "library"):
        p.add_argument(key, type=Path)
    p.add_argument("--inject-mismatch", action="store_true")
    p.add_argument("--walk", action="store_true", help="start from the authored seat spawn")
    p.add_argument("--trace-private", type=Path, help="output a private checkpoint trace")
    a = p.parse_args()
    try:
        run(a.archive, a.fixture, a.library, a.inject_mismatch, a.walk, a.trace_private)
    except (OSError, ValueError, IndexError, KeyError, TypeError) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
