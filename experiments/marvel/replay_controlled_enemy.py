"""Verify a selected Bug Attack1 can damage a controlled player target once.

The fixture supplies a granted attack slot, token, and eligible target.
It is not a test of stock AI selection or of a running game.
"""
import argparse
import ctypes as C
import json
import math
import struct
from pathlib import Path
import sys

from replay_combat_overlap import Box, HitVictim, project
from replay_ground_walk import SCENE, Reader, get_many, markers, scene_actor_anchors

BUG = b"/Actor2d/Enemy/BugTrooperMelee.zpbn"


class Approach(C.Structure):
    _fields_ = [("x", C.c_float), ("velocity", C.c_float)]


def bug_walk_fields(data):
    candidates = []
    for m in markers(data, "SoundIDReadWriter"):
        if m.start() < 16:
            continue
        low, high, acceleration, speed = struct.unpack_from("<4f", data, m.start()-16)
        if (low, high) != (-8, 8) or not all(math.isfinite(k) and 0 < k < 20000
                                             for k in (acceleration, speed)):
            continue
        r = Reader(data)
        r.pos = m.end()
        r.str()  # fall-in-hole sound
        r.flag()  # add triggered actor to wave
        pickup = r.str()
        if len(pickup) != 36:
            continue
        candidates.append((speed, acceleration))
    if len(candidates) != 1:
        raise ValueError("expected one Bug movement record before the fall-in-hole sound")
    return candidates[0]


def start_approach(archive, library):
    records = get_many(archive, [BUG, SCENE])
    speed, acceleration = bug_walk_fields(records[BUG])
    anchors = scene_actor_anchors(records[SCENE])
    hx, hy, hz = anchors["PlayerSpawner"]["position"]
    bx, by, bz = anchors["BugTrooperMelee_001"]["position"]
    if hy != by or hz != bz or hx >= bx:
        raise ValueError("expected authored equal-lane approach")
    lib = C.CDLL(str(library.resolve()))
    slot = lib.marvel_enemy_right_close_slot
    slot.argtypes = [C.c_float]*7 + [C.POINTER(C.c_float)]
    slot.restype = C.c_bool
    reached = lib.marvel_enemy_seek1d_arrived
    reached.argtypes = [Approach, C.c_float]
    reached.restype = C.c_bool
    step = lib.marvel_enemy_seek1d_step
    step.argtypes = [C.POINTER(Approach), C.c_int, C.c_float, C.c_float, C.c_float]
    step.restype = C.c_bool
    d = C.c_float()
    # Verified close-slot offsets for selected Attack1 and Spider, no RNG.
    if not slot(bx, hx, 8, 16, 74, 16, 0, C.byref(d)):
        raise ValueError("native slot rejected authored approach")
    position = Approach(bx, 0)
    def move(direction):
        if not step(C.byref(position), direction, speed, acceleration, 1/60):
            raise ValueError("native approach step rejected")
    for k in range(240):
        if reached(position, d.value):
            break
        move(-1)
    else:
        raise ValueError("native approach never reached its selected slot")
    if abs(d.value-562) > .002 or k != 27 or abs(position.x-566.6667) > .002:
        raise ValueError("authored approach witness mismatch")
    return position, move, (hx, hy, hz), (by, bz), k



class Gate(C.Structure):
    _fields_ = [("authority", C.c_bool), ("ai_disabled", C.c_bool), ("cooldown", C.c_float),
                ("has_target", C.c_bool), ("slot_occupied", C.c_bool), ("slot_type", C.c_uint),
                ("needs_token", C.c_bool), ("ring_owner_attackable", C.c_bool), ("token_held", C.c_bool),
                ("tokens_total", C.c_uint), ("tokens_in_use", C.c_uint), ("tokens_reserved", C.c_uint),
                ("close_to_slot", C.c_bool), ("special_priority", C.c_bool), ("selected_entry_valid", C.c_bool)]


class State(C.Structure):
    _fields_ = [("frame", C.c_size_t), ("count", C.c_size_t), ("delay", C.c_float),
                ("effective_damage", C.c_float), ("attack_id", C.c_uint32), ("attacking", C.c_bool)]


class Witness(C.Structure):
    _fields_ = [("frame", C.c_size_t), ("damage", C.c_int32), ("target_hp", C.c_int32),
                ("overlapping", C.c_bool), ("duplicate", C.c_bool), ("finished", C.c_bool)]


def run(a):
    if not 0 < a.fixture.stat().st_size <= 1024 * 1024:
        raise ValueError("invalid private fixture size")
    data = json.loads(a.fixture.read_text())
    bug, spider = data["bug"], data["spider"]
    atk = bug["attack"]
    frames = bug["animations"][atk["normal"]["start"]]["frames"]
    active = [i for i, f in enumerate(frames) if f["attack_boxes"]]
    if len(frames) != 6 or active != [3] or len(frames[3]["attack_boxes"]) != 1:
        raise ValueError("not the expected ordinary single-hit enemy clip")
    hurt = spider["animations"]["Idle"]["frames"][0]["hurt_boxes"][0][0]
    rect = frames[3]["attack_boxes"][0][0]
    arrays = (Box * len(frames))()
    arrays[3] = project(rect, atk["depth"], 1, facing_left=True)
    # Controlled equal-lane target, placed one pixel inside the left edge
    # with compatible masks. This matches the verified Spider depth range,
    # but does not exercise the game's defender logic.
    x = arrays[3].x - hurt[0] - hurt[2] + 1
    target = project(hurt, (-8, 8), 2, x=x)
    approach = start_approach(a.archive, a.seek_library) if a.archive else None
    if approach:
        position, brake, (hx, hy, hz), (by, bz), approach_ticks = approach
        target = project(hurt, (-8,8), 2, x=hx, y=hy, z=hz)
    dur = (C.c_float * len(frames))(*(f["duration_s"] for f in frames))
    lib = C.CDLL(str(a.library.resolve()))
    begin = lib.marvel_controlled_enemy_begin
    begin.argtypes = [C.POINTER(State), Gate, C.POINTER(C.c_float), C.c_size_t,
                      C.c_uint32, C.c_float]
    begin.restype = C.c_bool
    tick = lib.marvel_controlled_enemy_tick
    tick.argtypes = [C.POINTER(State), C.POINTER(C.c_float), C.POINTER(Box),
                     Box, C.POINTER(HitVictim), C.c_float, C.POINTER(Witness)]
    tick.restype = C.c_bool

    s = State()
    gate = Gate(True, False, 1, True, True, 1, True, True, False, 1, 1, 0,
                True, False, True)
    # Explicit neutral/normal-difficulty modifier, no armor or defense.
    damage = atk["player_damage_override"] or atk["base_damage"]
    def start():
        return begin(C.byref(s), gate, dur, len(frames), 101, damage)
    if start():
        raise ValueError("initial cooldown should block")
    gate.cooldown = 0
    if start():
        raise ValueError("exhausted token budget should block")
    gate.token_held = True
    gate.close_to_slot = False
    if start():
        raise ValueError("slot proximity gate should block")
    gate.close_to_slot = True
    if not start() or start():
        raise ValueError("granted selected attack did not start exactly once")

    ids = (C.c_uint32 * 4)()
    hero = HitVictim(51, False, True, ids, 0, len(ids))
    hits, duplicates, strike_x = [], 0, None
    for i in range(240):
        if approach:
            arrays[3] = project(rect, atk["depth"], 1, x=position.x, y=by, z=bz, facing_left=True)
        w = Witness()
        if not tick(C.byref(s), dur, arrays, target, C.byref(hero), 1/60, C.byref(w)):
            raise ValueError("native enemy step failed")
        if w.damage:
            if w.frame != active[0]:
                raise ValueError("damage occurred outside the authored attack frame")
            hits.append(w.damage)
            if approach:
                strike_x = position.x
        duplicates += w.duplicate
        if approach:
            brake(0)
        if w.finished:
            break
    else:
        raise ValueError("enemy attack did not finish")
    if hits != [10 + int(a.inject_mismatch)] or duplicates != 2 or hero.hp != 41:
        # 3 native visits to the active 50 ms frame at 60 Hz in this model.
        raise ValueError("expected one 10-damage hit and two suppressed subsequent visits")
    if approach:
        if strike_x is None or abs(strike_x-561) > .002 or position.velocity != 0:
            raise ValueError("antic braking witness mismatch")
        print(f"PASS: Bug approached in {approach_ticks} steps, braked to X={strike_x:.3f}, "
              f"hit authored Spider spawn once (51→41 HP), finished clip in {i+1} steps.")
    else:
        print(f"PASS: granted Bug attack finished in {i+1} host ticks; 51→41 HP, repeat damage suppressed.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("fixture", type=Path)
    p.add_argument("library", type=Path)
    p.add_argument("--archive", type=Path, help="owned archive for the post-drop-in approach replay")
    p.add_argument("--seek-library", type=Path)
    p.add_argument("--inject-mismatch", action="store_true")
    try:
        a = p.parse_args()
        if bool(a.archive) != bool(a.seek_library):
            raise ValueError("approach replay requires both --archive and --seek-library")
        run(a)
    except (OSError, ValueError, KeyError, IndexError, TypeError) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
