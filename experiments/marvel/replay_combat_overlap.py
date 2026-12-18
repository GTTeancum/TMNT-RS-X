"""Exercise the C overlap filter with locally recovered authored boxes.

Args: private combat_fixture.json and the three shared C libraries.
Positions, activity and mask values are controlled test inputs, not a
recording of an actual match. Damage uses a deliberately neutral fixture.
"""
import argparse
import ctypes as C
import json
import sys
from pathlib import Path


class Box(C.Structure):
    _fields_ = [
        ("x", C.c_int32), ("y", C.c_int32), ("width", C.c_int32),
        ("height", C.c_int32), ("world_y", C.c_float),
        ("depth_min", C.c_float), ("depth_max", C.c_float),
        ("mask", C.c_uint32), ("actor", C.c_uint32), ("active", C.c_bool),
    ]


class HitVictim(C.Structure):
    _fields_ = [
        ("hp", C.c_int32), ("invulnerable", C.c_bool), ("can_be_hurt", C.c_bool),
        ("ids", C.POINTER(C.c_uint32)), ("used", C.c_size_t), ("capacity", C.c_size_t),
    ]


def project(rect, depth, actor, x=0, y=0, z=0, facing_left=False):
    # Controlled fixture has scale 1, origin zero and no rotation.
    rx, ry, w, h = rect
    if facing_left:
        rx = -w - rx
    if w <= 0 or h <= 0:
        raise ValueError("nonpositive fixture box")
    return Box(int(x) + rx, int(y - z) + ry, w, h, y,
               y + depth[0], y + depth[1], 1, actor, True)


def run(fixture, library, animation_library, hit_library):
    if fixture.stat().st_size > 1024 * 1024:
        raise ValueError("oversize combat fixture")
    data = json.loads(fixture.read_text())
    spider, bug = data["spider"], data["bug"]
    attack = spider["attack"]
    frames = spider["animations"][attack["normal"]["start"]]["frames"]
    live_frames = [i for i, f in enumerate(frames) if f["attack_boxes"]]
    if live_frames != [2]:
        raise ValueError("reference attack fixture shape did not match")
    (attack_rect, _) = frames[live_frames[0]]["attack_boxes"][0]
    (hurt_rect, _) = bug["animations"]["Idle"]["frames"][0]["hurt_boxes"][0]
    # This enemy's vulnerability and its melee record were independently
    # checked to have matching depth in this fixture. No live mask inferred.
    victim_depth = bug["attack"]["depth"]
    atk_depth = attack["depth"]
    c = C.CDLL(str(library.resolve())).marvel_combat_overlap
    c.argtypes = (Box, Box, C.c_bool)
    c.restype = C.c_bool
    checks = 0

    def check(label, a, b, expected):
        nonlocal checks
        got = c(a, b, True)
        if got != expected:
            raise ValueError(f"{label}: expected {expected}, got {got}")
        checks += 1

    for left in (False, True):
        a = project(attack_rect, atk_depth, 1, facing_left=left)
        hx, _, hw, _ = hurt_rect
        edge = a.x - hx - hw if left else a.x + a.width - hx
        inside = edge + (1 if left else -1)
        check("one pixel of X overlap", a, project(hurt_rect, victim_depth, 2, x=inside), True)
        check("X edge touch", a, project(hurt_rect, victim_depth, 2, x=edge), False)

        y_edge = atk_depth[1] - victim_depth[0]
        check("one unit of lane overlap", a,
              project(hurt_rect, victim_depth, 2, x=inside, y=y_edge - 1), True)
        check("lane edge touch", a,
              project(hurt_rect, victim_depth, 2, x=inside, y=y_edge), False)

        # Test authoring across the full clip at this fixed placement.
        b = project(hurt_rect, victim_depth, 2, x=inside)
        for i, frame in enumerate(frames):
            candidates = [project(rect, atk_depth, 1, facing_left=left)
                          for rect, _ in frame["attack_boxes"]]
            got = any(c(candidate, b, True) for candidate in candidates)
            expected = i == live_frames[0]
            if got != expected:
                raise ValueError(f"frame {i}: expected {expected}, got {got}")
            checks += 1
    step = C.CDLL(str(animation_library.resolve())).marvel_step_forward
    step.argtypes = [C.POINTER(C.c_float), C.c_size_t, C.POINTER(C.c_size_t),
                     C.POINTER(C.c_float), C.c_float, C.c_float]
    step.restype = C.c_int
    durations = (C.c_float * len(frames))(*(f["duration_s"] for f in frames))
    current = C.c_size_t(0)
    left = C.c_float(durations[0])
    tick_checks = 0
    accept = C.CDLL(str(hit_library.resolve())).marvel_accept_single_hit
    accept.argtypes = [C.POINTER(HitVictim), C.c_uint32, C.c_float, C.POINTER(C.c_int32)]
    accept.restype = C.c_int
    seen = (C.c_uint32 * 4)()
    victim = HitVictim(100, False, True, seen, 0, len(seen))
    # No-defense/neutral fixture, not the output of a retail damage trace.
    neutral_damage = attack["base_damage"]
    landed = []



    def tick(dt, expected_status, expected_frame, hit_expected):
        nonlocal tick_checks
        status = step(durations, len(frames), C.byref(current), C.byref(left), dt, 1.0)
        if (status, current.value) != (expected_status, expected_frame):
            raise ValueError("authored animation advanced differently from fixture expectation")
        frame = frames[current.value]
        hit = any(c(project(rect, atk_depth, 1), timed_target, True)
                  for rect, _ in frame["attack_boxes"])
        if hit != hit_expected:
            raise ValueError("wrong hit candidate during authored animation stepping")
        if hit:
            delta = C.c_int32()
            status = accept(C.byref(victim), 1, neutral_damage, C.byref(delta))
            landed.append((status, delta.value, victim.hp))
        tick_checks += 1

    normal = project(attack_rect, atk_depth, 1)
    timed_target = project(hurt_rect, victim_depth, 2,
                           x=normal.x + normal.width - hurt_rect[0] - 1)
    # A very large tick still cannot skip the next authored frame. Check
    # the pre-hit, active, held-active, recovery and end boundaries.
    tick(1.0, 1, 1, False)
    tick(1.0, 1, 2, True)
    tick(durations[2] / 2, 0, 2, True)
    tick(1.0, 1, 3, False)
    tick(1.0, 1, 4, False)
    tick(1.0, 2, 4, False)
    if landed != [(2, 20, 80), (0, 0, 80)] or victim.used != 1:
        raise ValueError("neutral first hit did not apply once across repeated active ticks")
    print(f"PASS: {checks} authored-box checks, {tick_checks} animation ticks, "
          "one neutral hit and one suppressed repeat.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("fixture", type=Path)
    p.add_argument("library", type=Path)
    p.add_argument("animation_library", type=Path)
    p.add_argument("hit_library", type=Path)
    args = p.parse_args()
    try:
        run(args.fixture, args.library, args.animation_library, args.hit_library)
    except (OSError, TypeError, ValueError, KeyError, IndexError) as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
