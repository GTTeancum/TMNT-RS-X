"""Test the hurt clock with owned Normal damage and Stage01 actor settings.

The fixture supplies the freeze gate directly; it doesn't simulate the
game's hit-freeze scheduler, defend/armor states, or hitstun rendering.
"""
import argparse
import ctypes as C
import math
from pathlib import Path
import struct
import sys

from recover_combat import ParseError, Reader, get_many, markers


def normal_damage(data):
    found = []
    for mark in markers(data, "DamageTypeReadWriter"):
        r = Reader(data[mark.end():])
        r.str()
        r.u32()
        for _ in range(6):
            r.flag()
        r.str()
        r.u32()
        r.flag()
        elemental = r.u32()
        freeze, hurt, from_enemy = (r.unpack("<f") for _ in range(3))
        r.flag()
        r.flag()
        name = r.str()
        if name == "Normal":
            if not all(math.isfinite(v) and 0 <= v <= 10 for v in (freeze, hurt, from_enemy)):
                raise ParseError("invalid Normal timer fields")
            found.append(dict(elemental=elemental, freeze=freeze, hurt=hurt, from_enemy=from_enemy))
    if len(found) != 1:
        raise ParseError("expected one Normal damage type")
    return found[0]


def actor_hurt_factor(data):
    found = []
    for marker in markers(data, "AnimationIDReadWriter"):
        r = Reader(data[marker.start():])
        try:
            r.expect("ParisSerializer.AnimationIDReadWriter")
            if r.str().lower() != "hitstun":
                continue
            r.expect("ParisSerializer.AnimationIDReadWriter")
            r.str()
            value = r.unpack("<f")
            r.expect("ParisSerializer.SoundIDReadWriter")
            r.str()
            r.expect("ParisSerializer.AnimationIDReadWriter")
            if r.str().lower() == "idle" and math.isfinite(value) and 0 <= value <= 10:
                found.append(value)
        except ValueError:
            continue
    if len(found) != 1:
        raise ParseError("expected one matched Character hurt factor")
    return found[0]


def first_bug_factor(scene):
    found = []
    for marker in markers(scene, "EnemyReadWriter"):
        p = marker.end()
        end = p + struct.unpack_from("<I", scene, p)[0]
        if not p+4 <= end <= len(scene):
            raise ParseError("invalid scene actor length")
        r = Reader(scene[p+4:end])
        r.str()
        if r.u32():
            continue
        r.str()
        if r.str() == "BugTrooperMelee_001":
            found.append(actor_hurt_factor(bytes(r.data)))
    if len(found) != 1:
        raise ParseError("expected one first Stage01 Bug Trooper")
    return found[0]


def run(a):
    settings = b"/Global/GameSettings.zpbn"
    scene = b"/Level/Scene2d/Level01/Level01.zpbn"
    spider = b"/Actor2d/Player/Spiderman.zpbn"
    data = get_many(a.archive, [settings, scene, spider])
    normal = normal_damage(data[settings])
    bug_factor = first_bug_factor(data[scene])
    spider_factor = actor_hurt_factor(data[spider])
    lib = C.CDLL(str(a.library.resolve()))
    start = lib.marvel_hurt_duration
    start.argtypes = [C.c_float, C.c_float]
    start.restype = C.c_float
    finish = lib.marvel_finish_hurt_tick
    finish.argtypes = [C.POINTER(C.c_float), C.c_float, C.c_bool]
    finish.restype = C.c_bool
    checks = 0
    for duration, factor in [(normal["hurt"], bug_factor), (normal["from_enemy"], spider_factor)]:
        expected = C.c_float(duration * factor).value
        if expected <= 0:
            raise ParseError("fixture needs a positive authored hurt clock")
        timer = C.c_float(start(duration, factor))
        if timer.value != expected + (1.0 if a.inject_mismatch else 0.0):
            raise ParseError("native hurt duration did not match authored reference")
        checks += 1
        if finish(C.byref(timer), normal["freeze"], True) or timer.value != expected:
            raise ParseError("frozen tick changed or finished the clock")
        checks += 1
        if finish(C.byref(timer), expected/2, False) or timer.value <= 0:
            raise ParseError("unfrozen half tick finished early")
        checks += 1
        if not finish(C.byref(timer), timer.value, False) or timer.value != 0:
            raise ParseError("hurt clock did not finish at equality")
        checks += 1
    print(f"PASS: {checks} authored hurt-clock checks for the first enemy and hero.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    p.add_argument("library", type=Path)
    p.add_argument("--inject-mismatch", action="store_true")
    try:
        run(p.parse_args())
    except (OSError, EOFError, ValueError, KeyError, struct.error) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
