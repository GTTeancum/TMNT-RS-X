"""Feed owned first Bug drop/approach/strike data through one C runtime.

The trigger, right-close slot, selected attack and neutral defender are
controlled fixtures; actual camera activation and enemy decisions are not.
"""
import argparse
import ctypes as C
import json
from pathlib import Path
import sys

from recover_combat import get_many, read_anim
from replay_bug_dropin import BUG_ANIM
from replay_combat_overlap import Box, project
from replay_controlled_enemy import BUG, bug_walk_fields
from replay_ground_walk import SCENE, scene_actor_anchors


class Config(C.Structure):
    _fields_ = [(n,C.c_float) for n in ("spawn_x","ground_z","target_x",
                "speed","acceleration","damage")] + [
        ("land",C.c_float*3),("attack",C.c_float*6),("left_box_at_zero",Box),("target",Box)]


class Witness(C.Structure):
    _fields_ = [("phase",C.c_int),("drop_phase",C.c_int),("x",C.c_float),("z",C.c_float),
                ("velocity_x",C.c_float),("frame",C.c_size_t),("hero_hp",C.c_int32),
                ("harm",C.c_int32),("duplicate",C.c_bool),("combat_entered",C.c_bool)]


def run(a):
    if not 0 < a.fixture.stat().st_size <= 1024*1024:
        raise ValueError("invalid private fixture size")
    raw=get_many(a.archive,[SCENE,BUG,BUG_ANIM])
    data=json.loads(a.fixture.read_text())
    bug,hero=data["bug"],data["spider"]
    anchors=scene_actor_anchors(raw[SCENE])
    hx,hy,hz=anchors["PlayerSpawner"]["position"]
    bx,by,bz=anchors["BugTrooperMelee_001"]["position"]
    if by!=hy or bz!=hz or hz!=0:
        raise ValueError("unexpected first encounter lane")
    move=bug_walk_fields(raw[BUG])
    animations,_=read_anim(raw[BUG_ANIM])
    land=animations["Land"]
    authored=bug["attack"]
    strike=bug["animations"][authored["normal"]["start"]]["frames"]
    if len(land["frames"])!=3 or not land["cycle_on_last_frame"] or len(strike)!=6:
        raise ValueError("unexpected authored sequence")
    if [i for i,f in enumerate(strike) if f["attack_boxes"]]!=[3] or len(strike[3]["attack_boxes"])!=1:
        raise ValueError("unexpected first strike geometry")
    target_box=project(hero["animations"]["Idle"]["frames"][0]["hurt_boxes"][0][0],
                       (-8,8),2,x=hx,y=hy,z=hz)
    strike_box=project(strike[3]["attack_boxes"][0][0],authored["depth"],1,
                       y=by,z=bz,facing_left=True)
    cfg=Config(bx,bz,hx,*move,authored["player_damage_override"] or authored["base_damage"],
               (C.c_float*3)(*(f["duration_s"] for f in land["frames"])),
               (C.c_float*6)(*(f["duration_s"] for f in strike)),strike_box,target_box)
    lib=C.CDLL(str(a.library.resolve()))
    size=lib.marvel_first_bug_state_size
    size.restype=C.c_size_t
    start=lib.marvel_first_bug_start
    start.argtypes=[C.c_void_p,C.POINTER(Config),C.c_int32]
    start.restype=C.c_bool
    tick=lib.marvel_first_bug_tick
    tick.argtypes=[C.c_void_p,C.POINTER(Witness)]
    tick.restype=C.c_bool
    nbytes=size()
    if not 0<nbytes<=4096:
        raise ValueError("invalid native state size")
    state=(C.c_uint64*((nbytes+7)//8))()
    if not start(state,C.byref(cfg),51):
        raise ValueError("native sequence rejected owned configuration")
    phases, hits, repeats, entry = set(), [], 0, 0
    w=Witness()
    for n in range(180):
        if not tick(state,C.byref(w)):
            raise ValueError("native sequence tick rejected")
        phases.add(w.phase)
        entry+=w.combat_entered
        repeats+=w.duplicate
        if w.harm:
            if w.phase!=2 or w.frame!=3 or abs(w.x-561)>.003 or w.z!=0 or entry!=1:
                raise ValueError("native strike outside expected active frame and position")
            hits.append(w.harm)
        if w.phase==3:
            break
    if phases!={0,1,2,3} or hits!=[10+int(a.inject_mismatch)] or entry!=1 or repeats!=2 or w.hero_hp!=41:
        raise ValueError("native sequence outcome did not match authored controlled route")
    print(f"PASS: single native Bug replay completed all phases in {n+1} host ticks; "
          "one combat entry, one hit (51→41 HP), two repeats suppressed.")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("archive","fixture","library"):
        p.add_argument(name,type=Path)
    p.add_argument("--inject-mismatch",action="store_true")
    try:
        run(p.parse_args())
    except (OSError,ValueError,EOFError,KeyError,IndexError,TypeError) as e:
        print(f"FAIL: {e}",file=sys.stderr)
        return 1
    return 0


if __name__=="__main__":
    sys.exit(main())
