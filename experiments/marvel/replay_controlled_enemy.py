"""Verify a selected Bug Attack1 can damage a controlled player target once.

The fixture supplies a granted attack slot, token, and eligible target.
It is not a test of stock AI selection or of a running game.
"""
import argparse
import ctypes as C
import json
from pathlib import Path
import sys

from replay_combat_overlap import Box, HitVictim, project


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
    hits, duplicates = [], 0
    for i in range(240):
        w = Witness()
        if not tick(C.byref(s), dur, arrays, target, C.byref(hero), 1/60, C.byref(w)):
            raise ValueError("native enemy step failed")
        if w.damage:
            if w.frame != active[0]:
                raise ValueError("damage occurred outside the authored attack frame")
            hits.append(w.damage)
        duplicates += w.duplicate
        if w.finished:
            break
    else:
        raise ValueError("enemy attack did not finish")
    if hits != [10 + int(a.inject_mismatch)] or duplicates != 2 or hero.hp != 41:
        # 3 native visits to the active 50 ms frame at 60 Hz in this model.
        raise ValueError("expected one 10-damage hit and two suppressed subsequent visits")
    print(f"PASS: granted Bug attack finished in {i+1} host ticks; 51→41 HP, repeat damage suppressed.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("fixture", type=Path)
    p.add_argument("library", type=Path)
    p.add_argument("--inject-mismatch", action="store_true")
    try:
        run(p.parse_args())
    except (OSError, ValueError, KeyError, IndexError, TypeError) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
