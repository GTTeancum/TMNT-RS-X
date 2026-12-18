"""Drive one fixed solo handoff from attack to reserve hero in a host fixture.

The private archive supplies authored frame boxes, base damage and swap
settings. Position, pad-action timing and neutral damage gates are fixed
test inputs; this is not a retail level, enemy AI or hardware run.
"""
import argparse
import ctypes as C
import json
from pathlib import Path
import sys

from recover_combat import ParseError, get_many
from replay_combat_overlap import Box, HitVictim, project
from replay_ground_swap import Slot, Team, clean_swap_settings


def bind(path, name, args, result):
    fn = getattr(C.CDLL(str(path.resolve())), name)
    fn.argtypes, fn.restype = args, result
    return fn


def trace(data, config, libraries):
    spider = data["spider"]
    bug = data["bug"]
    attack = spider["attack"]
    clip_name = attack["normal"]["start"]
    frames = spider["animations"][clip_name]["frames"]
    victim_frame = bug["animations"]["Idle"]["frames"][0]

    overlap = bind(libraries / "libcombat_overlap.so", "marvel_combat_overlap",
                   [Box, Box, C.c_bool], C.c_bool)
    step = bind(libraries / "libanimation_step.so", "marvel_step_forward",
                [C.POINTER(C.c_float), C.c_size_t, C.POINTER(C.c_size_t),
                 C.POINTER(C.c_float), C.c_float, C.c_float], C.c_int)
    damage = bind(libraries / "libsingle_hit.so", "marvel_accept_single_hit",
                  [C.POINTER(HitVictim), C.c_uint32, C.c_float,
                   C.POINTER(C.c_int32)], C.c_int)
    buffer = bind(libraries / "libteam_swap.so", "marvel_update_swap_buffer",
                  [C.c_float]*3 + [C.c_bool]*4, C.c_float)
    swap = bind(libraries / "libteam_swap.so", "marvel_ground_tap_swap",
                [C.POINTER(Team), C.POINTER(C.c_bool)] + [C.c_bool]*5 + [C.c_int32],
                C.c_int)

    active_boxes = [b[0] for f in frames for b in f["attack_boxes"]]
    if len(active_boxes) != 1:
        raise ParseError("first encounter requires a single authored strike box")
    hurt_rect = victim_frame["hurt_boxes"][0][0]
    x0, y0 = 146, 123
    # Put the opponent inside the reach in a neutral input scenario.
    target_x = x0 + active_boxes[0][0] + active_boxes[0][2] - hurt_rect[0] - 16
    target = project(hurt_rect, bug["attack"]["depth"], 2, x=target_x, y=y0)
    ids = (C.c_uint32 * 4)()
    victim = HitVictim(100, False, True, ids, 0, len(ids))
    # These are deliberately different initial slot values to detect
    # accidentally copying one hero's health or ammo into the other.
    p = Team((Slot * 2)(
        Slot(51, 0, 2, 1.0, False, True, True, True, x0, y0, 0, False),
        Slot(93, 0, 9, 1.0, False, True, True, False, 0, 0, 0, False)), 0, 2, False)
    durations = (C.c_float * len(frames))(*(f["duration_s"] for f in frames))
    current, left = C.c_size_t(0), C.c_float(durations[0])
    rows = []
    dt = 1 / 60
    applied = repeated = 0

    def row(frame, event):
        active = p.heroes[p.active]
        rows.append(dict(tick=len(rows), hero=("spider", "cap")[p.active],
                         hero_x=active.x, hero_y=active.y, hero_hp=active.hp,
                         hero_ammo=active.ammo, hero_energy=active.energy,
                         hero_clip=frame[0], hero_frame=frame[1],
                         bug_clip="Hitstun" if victim.hp < 100 else "Idle",
                         bug_x=target_x, bug_y=y0, bug_hp=victim.hp, event=event))

    row(("Idle", 0), "ready")
    for _ in range(240):
        frame = frames[current.value]
        status = "attack"
        for rect, _ in frame["attack_boxes"]:
            if overlap(project(rect, attack["depth"], 1, x=x0, y=y0), target, True):
                delta = C.c_int32()
                r = damage(C.byref(victim), 1, attack["base_damage"], C.byref(delta))
                if r == 2 and delta.value == int(attack["base_damage"]):
                    applied += 1
                    status = "hit"
                elif r == 0 and not delta.value:
                    repeated += 1
                    status = "same attack suppressed"
                else:
                    raise ParseError("unexpected accepted-hit result")
        row((clip_name, current.value), status)
        s = step(durations, len(frames), C.byref(current), C.byref(left), dt, 1)
        if s == 2:
            break
        if s < 0:
            raise ParseError("invalid animation step")
    else:
        raise ParseError("attack failed to reach end boundary")
    if applied != 1 or repeated < 1 or victim.used != 1 or victim.hp != 80:
        raise ParseError("first swing did not produce exactly one neutral hit")

    timer = buffer(0, dt, config["input_buffer_s"], True, True, False, False)
    pending = C.c_bool(timer > 0)
    if swap(C.byref(p), C.byref(pending), False, False, True, False, False,
            config["energy_cost"]) != 0:
        raise ParseError("swap press changed control")
    row(("Idle", 0), "swap pressed")
    timer = buffer(timer, dt, config["input_buffer_s"], False, False, False, False)
    pending = C.c_bool(timer > 0)
    if swap(C.byref(p), C.byref(pending), True, False, True, False, False,
            config["energy_cost"]) != 2 or p.active != 1:
        raise ParseError("neutral release did not hand off control")
    if [(h.hp, h.energy, h.ammo) for h in p.heroes] != [(51, 0, 2), (93, 0, 9)]:
        raise ParseError("swap modified persistent hero slots")
    row(("Idle", 0), "reserve in control")
    return rows


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    p.add_argument("private_fixture_json", type=Path)
    p.add_argument("libraries", type=Path)
    args = p.parse_args()
    try:
        if args.private_fixture_json.stat().st_size > 1024 * 1024:
            raise ParseError("oversize combat fixture")
        path = b"/Global/GameSettings.zpbn"
        cfg = clean_swap_settings(get_many(args.archive, [path])[path])
        data = json.loads(args.private_fixture_json.read_text())
        print(json.dumps(trace(data, cfg, args.libraries.resolve()), indent=2))
    except (AttributeError, EOFError, IndexError, KeyError, OSError, ValueError) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
