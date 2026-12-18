"""Controlled Bug spawn drop and Land gate using its owned animation data.

The spawn event is supplied by the harness. This does not exercise #36 dispatch,
camera-wave activation, retail frame scheduling, stage collisions or AI.
"""
import argparse
import ctypes as C
from pathlib import Path
import sys

from recover_combat import get_many, read_anim
from replay_ground_walk import SCENE, scene_actor_anchors

BUG_ANIM = b"/Animations/Enemies/Bug/BugRank01.zpbn"
FALL, LAND, IDLE, COMBAT = range(4)
FRAME_END = 2


class Drop(C.Structure):
    _fields_ = [(n,C.c_float) for n in ("z","vz","floor","acceleration","terminal_speed")] + [
        ("phase",C.c_int),("collision_update_seen",C.c_bool)]


def run(a):
    owned = get_many(a.archive, [SCENE,BUG_ANIM])
    bug = scene_actor_anchors(owned[SCENE])["BugTrooperMelee_001"]["position"]
    if bug[2] != 0:
        raise ValueError("expected flat-floor spawn")
    animations,_ = read_anim(owned[BUG_ANIM])
    clip = animations["Land"]
    if len(clip["frames"]) != 3 or not clip["cycle_on_last_frame"]:
        raise ValueError("unexpected Land clip contract")
    durations = (C.c_float*3)(*(f["duration_s"] for f in clip["frames"]))
    if any(abs(got-want)>1e-6 for got,want in zip(durations,(.05,.08,.05))):
        raise ValueError("unexpected Land durations")
    lib = C.CDLL(str(a.drop.resolve()))
    start = lib.marvel_dropin_start
    start.argtypes = [C.POINTER(Drop)] + [C.c_float]*4
    start.restype = C.c_bool
    tick = lib.marvel_dropin_update
    tick.argtypes = [C.POINTER(Drop)] + [C.c_bool]*4
    tick.restype = C.c_bool
    physics = lib.marvel_dropin_physics
    physics.argtypes = [C.POINTER(Drop),C.c_float,C.c_bool]
    physics.restype = C.c_bool
    recover = lib.marvel_dropin_recover_below_target
    recover.argtypes = [C.POINTER(Drop)]
    recover.restype = C.c_bool
    step = C.CDLL(str(a.animation.resolve())).marvel_step_forward
    step.argtypes = [C.POINTER(C.c_float), C.c_size_t, C.POINTER(C.c_size_t),
                     C.POINTER(C.c_float), C.c_float, C.c_float]
    step.restype = C.c_int
    s = Drop()
    ptr = C.byref(s)
    # Static source constants for the neutral offline drop; no runtime overrides.
    if not start(ptr,270,bug[2],800,1800) or s.z != 290 or s.vz != 0:
        raise ValueError("native controlled launch mismatch")
    if tick(ptr,False,True,True,False) or s.collision_update_seen or s.phase != FALL:
        raise ValueError("disabled motion wrongly armed or ended Fall")
    for n in range(1,52):
        if tick(ptr,True,False,True,False) or s.phase != FALL:
            raise ValueError("early landing or combat")
        if not physics(ptr,1/60,True):
            raise ValueError("drop physics refused controlled step")
        expected = max(0,290-800*n*(n+1)/(2*60**2))
        if abs(s.z-expected)>.003:
            raise ValueError("drop diverged from independent flat-floor oracle")
    if s.z != 0 or s.vz != 0 or recover(ptr):
        raise ValueError("normal floor clamp failed or entered strict fallback")
    if tick(ptr,True,True,True,False) or s.phase != LAND:
        raise ValueError("landing did not wait for the grounded poll")
    frame, delay = C.c_size_t(0), C.c_float(durations[0])
    for n in range(1,31):
        event = step(durations,3,C.byref(frame),C.byref(delay),1/60,1)
        if event < 0 or tick(ptr,True,True,True,event==FRAME_END):
            raise ValueError("Land incorrectly entered combat during clip playback")
        if event == FRAME_END:
            break
        if s.phase != LAND:
            raise ValueError("Land not held until clip finished")
    if n != 11 + int(a.inject_mismatch) or s.phase != IDLE:
        raise ValueError("expected authored Land end and nested idle before combat")
    if not tick(ptr,True,True,True,False) or s.phase != COMBAT or tick(ptr,True,True,True,False):
        raise ValueError("expected exactly one controlled combat entry")
    print(f"PASS: explicit Bug drop: 51 physics steps, {n} Land steps, one subsequent combat entry.")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("archive","drop","animation"):
        p.add_argument(name,type=Path)
    p.add_argument("--inject-mismatch",action="store_true")
    try:
        run(p.parse_args())
    except (OSError,ValueError,EOFError,KeyError,TypeError) as e:
        print(f"FAIL: {e}",file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
