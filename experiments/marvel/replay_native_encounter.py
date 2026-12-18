"""Drive recovered attack and swap data through one native C fixture.

This consumes an owned archive and a private recovered combat fixture.
Actions and placement are controlled, not recorded retail input.
"""
import argparse
import ctypes as C
import json
from pathlib import Path
import sys

from recover_combat import ParseError, get_many
from replay_ground_swap import clean_swap_settings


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


class Witness(C.Structure):
    _fields_ = [("active_hero", C.c_uint), ("attack_frame", C.c_size_t)] + [
        (n, C.c_int32) for n in ("hero_hp", "hero_energy", "hero_ammo", "victim_hp", "damage")
    ] + [(n, C.c_bool) for n in ("attacking", "duplicate", "swapped")]


def run(archive, fixture, native, mismatch=False):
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

    def run_tick(edge=False, pressed=False, held=False, released=False):
        nonlocal ticks, dup
        w = Witness()
        if not tick(f, 1/60, edge, pressed, held, released, C.byref(w)):
            raise ParseError("native scene failed to tick")
        ticks += 1
        if w.damage:
            hits.append(w.damage)
        dup += w.duplicate
        return w

    try:
        if run_tick().active_hero != 0:
            raise ParseError("wrong opening hero")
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
        if w.victim_hp != 80 or hits != [20] or dup != 1:
            raise ParseError("handoff changed combat state")
    finally:
        destroy(f)
    print(f"PASS: {ticks} ticks through one native fixture, one hit, one repeat suppressed and one swap.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ("archive", "fixture", "library"):
        p.add_argument(key, type=Path)
    p.add_argument("--inject-mismatch", action="store_true")
    a = p.parse_args()
    try:
        run(a.archive, a.fixture, a.library, a.inject_mismatch)
    except (OSError, ValueError, IndexError, KeyError, TypeError) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
