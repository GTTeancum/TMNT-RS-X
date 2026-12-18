"""Verify the clean two-hero swap with settings recovered from an owned archive.

Requires libarchive.so.13 and a shared library built from team_swap.c.
Tests abstract press and release; not runtime input mapping, FX or assists.
"""
import argparse
import ctypes as C
from pathlib import Path
import sys

from recover_combat import ParseError, Reader, get_many

def clean_swap_settings(b):
    import math, re
    matches = []
    for m in re.finditer(rb'\x07Stage01', b):
        r = Reader(b); r.pos = m.start()
        try:
            r.expect('Stage01')  # GameSettings.FirstStageName, not Cosmic Vault refs.
            r.take(8 * 4)  # FlightFloorOffset through FlyingZMaxSpeed.
            contexts = tuple(r.str() for _ in range(3))
            if not (contexts[0].startswith('Paris.Game.Menu.') and
                    contexts[1].startswith('Paris.Game.Menu.') and
                    contexts[2].startswith('Paris.Game.Menu.MainMenu,')):
                continue
            r.take(15 * 4)  # GrabFacingDistanceThreshold through GravityMaxSpeed.
            n = r.u32()
            if not 0 < n <= 128:
                continue
            for _ in range(n):
                r.expect('ParisSerializer.HeroRankReadWriter')
                r.take(8)  # RankReward enum, XP.
            reward = r.u32()
            link = r.unpack('<f')
            power_cancel = r.unpack('<f')
            cost = r.u32()
            r.take(8)  # Fade + flash RGBA.
            flash, freeze_fx, visual = (r.unpack('<f') for _ in range(3))
            r.take(7 * 4)  # HitShake (3), HP refills by difficulty (3), in-combat (1).
            buffer_s = r.unpack('<f')
            pause_buffer_s = r.unpack('<f')
            vals = [link, power_cancel, flash, freeze_fx, visual, buffer_s, pause_buffer_s]
            if not all(math.isfinite(t) and 0 <= t <= 60 for t in vals) or buffer_s <= 0:
                continue
            if cost > 100000 or reward > 100000:
                continue
            matches.append(dict(energy_cost=cost, input_buffer_s=buffer_s,
                                attack_link_s=link, power_cancel_s=power_cancel,
                                visual_fx_s=visual))
        except (ParseError, UnicodeDecodeError, ValueError):
            continue
    if len(matches) != 1:
        raise ParseError(f'clean swap settings: expected 1 matching schema, found {len(matches)}')
    return matches[0]

class Slot(C.Structure):
    _fields_ = [
        ("hp", C.c_int32), ("energy", C.c_int32), ("ammo", C.c_int32),
        ("energy_cost_scale", C.c_float), ("disabled", C.c_bool),
        ("used", C.c_bool), ("actor_present", C.c_bool), ("actor_active", C.c_bool),
        ("x", C.c_float), ("y", C.c_float), ("z", C.c_float), ("facing_left", C.c_bool),
    ]


class Team(C.Structure):
    _fields_ = [("heroes", Slot * 2), ("active", C.c_uint), ("hero_limit", C.c_uint),
                ("just_swapped", C.c_bool)]


def run(archive, library, mismatch=False):
    settings_path = b"/Global/GameSettings.zpbn"
    settings = clean_swap_settings(get_many(archive, [settings_path])[settings_path])
    lib = C.CDLL(str(library.resolve()))
    update = lib.marvel_update_swap_buffer
    update.argtypes = [C.c_float] * 3 + [C.c_bool] * 4
    update.restype = C.c_float
    attempt = lib.marvel_ground_tap_swap
    attempt.argtypes = [C.POINTER(Team), C.POINTER(C.c_bool)] + [C.c_bool] * 5 + [C.c_int32]
    attempt.restype = C.c_int
    t = Team((Slot * 2)(
        Slot(51, 0, 2, 1.0, False, True, True, True, 10, 8, 0, True),
        Slot(93, 0, 9, 1.0, False, True, True, False, 0, 0, 0, False)), 0, 2, False)
    duration = settings["input_buffer_s"]
    cost = settings["energy_cost"]
    checks = 0

    def verify(ok, description):
        nonlocal checks
        if not ok:
            raise ParseError(description)
        checks += 1

    def swap(timer, release):
        buffer = C.c_bool(timer > 0)
        status = attempt(C.byref(t), C.byref(buffer), release, False, True, False, False, cost)
        return status, buffer.value

    timer = update(0, 0, duration, True, True, False, False)
    verify(timer == duration and swap(timer, False) == (0, True), "press did not preserve control")
    timer = update(timer, duration / 2, duration, False, True, False, False)
    verify(timer == duration and swap(timer, False) == (0, True), "hold did not preserve control")
    expired = update(timer, duration, duration, False, False, False, False)
    verify(expired == 0 and swap(expired, True) == (0, False), "expired release accepted")
    verify(update(expired, 0, duration, False, True, False, False) == 0,
           "held input incorrectly revived expired buffer")
    timer = update(timer, duration / 2, duration, False, False, False, False)
    verify(t.active == 0 and swap(timer, True) == ((0 if mismatch else 2), False),
           "in-window zero-energy release did not swap")
    verify(t.active == 1 and t.just_swapped and t.heroes[1].actor_active, "control did not hand off")
    verify(t.heroes[0].actor_active and t.heroes[1].facing_left and t.heroes[1].x == 10
           and t.heroes[1].y == 8, "pose or outgoing actor state lost")
    verify([(s.hp, s.energy, s.ammo) for s in t.heroes] == [(51, 0, 2), (93, 0, 9)],
           "persistent slots changed on swap")
    verify(swap(duration, True) == (1, False), "same-tick swap-back should reject")
    # Explicitly simulate the scene's separate actor-out completion and latch reset.
    t.heroes[0].actor_active = False
    t.just_swapped = False
    verify(swap(duration, True) == (2, False) and t.active == 0, "swap-back failed")
    verify([(s.hp, s.energy, s.ammo) for s in t.heroes] == [(51, 0, 2), (93, 0, 9)],
           "persistent slots changed on swap-back")
    print(f"PASS: {checks} authored-rule ground swap checks, including zero-energy release and swap-back.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    p.add_argument("library", type=Path)
    p.add_argument("--inject-mismatch", action="store_true")
    args = p.parse_args()
    try:
        run(args.archive, args.library, args.inject_mismatch)
    except (OSError, EOFError, ValueError) as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
