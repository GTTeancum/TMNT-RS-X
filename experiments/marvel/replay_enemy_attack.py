"""Verify the authored first Bug attack clip against native collision timing.

The test explicitly selects the ordinary attack. It does not simulate enemy
decision-making, AI slot assignment, defense, or player damage scaling.
"""
import argparse
import ctypes as C
import json
from pathlib import Path
import sys

from replay_combat_overlap import Box, project


def run(a):
    if not 0 < a.fixture.stat().st_size <= 1024 * 1024:
        raise ValueError("invalid private fixture size")
    fixture = json.loads(a.fixture.read_text())
    bug, spider = fixture["bug"], fixture["spider"]
    attack = bug["attack"]
    frames = bug["animations"][attack["normal"]["start"]]["frames"]
    active = [i for i, f in enumerate(frames) if f["attack_boxes"]]
    if active != [3] or len(frames) != 6:
        raise ValueError("ordinary enemy clip does not match the supported fixture shape")
    attack_rect = frames[active[0]]["attack_boxes"][0][0]
    hurt_rect = spider["animations"]["Idle"]["frames"][0]["hurt_boxes"][0][0]
    # Equal-lane synthetic depth and compatible masks isolate frame choice.
    victim_depth = attack["depth"]
    step = C.CDLL(str(a.animation.resolve())).marvel_step_forward
    step.argtypes = [C.POINTER(C.c_float), C.c_size_t, C.POINTER(C.c_size_t),
                     C.POINTER(C.c_float), C.c_float, C.c_float]
    step.restype = C.c_int
    overlap = C.CDLL(str(a.overlap.resolve())).marvel_combat_overlap
    overlap.argtypes = [Box, Box, C.c_bool]
    overlap.restype = C.c_bool

    durations = (C.c_float * len(frames))(*(f["duration_s"] for f in frames))
    visits = 0
    for left in (False, True):
        attack_box = project(attack_rect, attack["depth"], 1, facing_left=left)
        hx, _, hw, _ = hurt_rect
        edge = attack_box.x - hx - hw if left else attack_box.x + attack_box.width - hx
        inside = edge + (1 if left else -1)
        victim = project(hurt_rect, victim_depth, 2, x=inside)
        outside = project(hurt_rect, victim_depth, 2, x=edge)
        frame = C.c_size_t(0)
        delay = C.c_float(durations[0])
        did_overlap = []
        seen = []
        for tick in range(240):
            seen.append(frame.value)
            attacks = [project(r, attack["depth"], 1, facing_left=left)
                       for r, _ in frames[frame.value]["attack_boxes"]]
            verdict = any(overlap(g, victim, True) for g in attacks)
            if verdict != (frame.value == (active[0] + int(a.inject_mismatch))):
                raise ValueError("native overlap differed from the expected authored enemy frame")
            if any(overlap(g, outside, True) for g in attacks):
                raise ValueError("strict edge should miss across the whole enemy clip")
            if verdict:
                did_overlap.append(tick)
            status = step(durations, len(frames), C.byref(frame), C.byref(delay), 1/60, 1.0)
            if status == 2:
                break
            if status < 0:
                raise ValueError("enemy clip failed native stepping")
        else:
            raise ValueError("enemy clip did not finish")
        if set(seen) != set(range(len(frames))) or not did_overlap:
            raise ValueError("did not exercise complete authored enemy clip")
        visits += len(seen)
    print(f"PASS: {visits} native enemy frame visits; both facings hit only on the authored active frame.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ("fixture", "animation", "overlap"):
        p.add_argument(key, type=Path)
    p.add_argument("--inject-mismatch", action="store_true")
    try:
        run(p.parse_args())
    except (OSError, ValueError, TypeError, IndexError, KeyError) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
