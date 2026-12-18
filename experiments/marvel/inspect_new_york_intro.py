"""Read and validate authored opening inputs without starting the game.

Checks the solo player spawn/translation in the cutscene and the initial
camera wave rows. No game file or extracted payload is written.
"""
import argparse
import math
from pathlib import Path
import struct
import sys
import zlib

from recover_combat import ParseError, Reader, get_many
from replay_ground_walk import SCENE
from replay_new_york import camera_blocks

P="ParisSerializer."
INTRO=b"/Cutscenes/Level01/Level01_IntroCutscene.zpbn"
CROWD=b"/Cutscenes/Level01/Level01_CrowdIntro.zpbn"
TROUBLE=b"/Cutscenes/Level01/Level01_SpidermanTrouble.zpbn"
EMPTY="00000000-0000-0000-0000-000000000000"


def float_field(r):
    value=r.unpack("<f")
    if not math.isfinite(value):
        raise ParseError("invalid finite cutscene field")
    return value


def position(r):
    return tuple(float_field(r) for _ in range(3))


def bounded_count(r, limit=256):
    n=r.u32()
    if n>limit:
        raise ParseError("invalid cutscene list length")
    return n


def read_cutscene(buf):
    r=Reader(buf)
    r.expect(P+"CutsceneReadWriter")
    casts={}
    for _ in range(bounded_count(r)):
        tag=r.str()
        if tag not in (P+"PlayerCastReadWriter",P+"GameObjectCutsceneCastReadWriter"):
            raise ParseError("unknown cast kind in this fixture")
        cast_id,name=r.str(),r.str()
        if cast_id in casts:
            raise ParseError("duplicate cast id")
        r.flag()
        float_field(r)
        r.str()
        r.flag()
        position(r)
        r.flag()
        position(r)
        r.str()
        r.flag()
        start=position(r)
        r.str()
        target=r.unpack("<B") if tag==P+"PlayerCastReadWriter" else r.str()
        casts[cast_id]=(name,start,target)
    chapters=[]
    for _ in range(bounded_count(r,32)):
        actions=[]
        for _ in range(bounded_count(r)):
            tag=r.str()
            if not tag.startswith(P) or not tag.endswith("CutsceneActionReadWriter") and tag not in (
                    P+"EasingTranslationActionReadWriter",P+"FollowPathActionReadWriter"):
                raise ParseError("unexpected cutscene action tag")
            identifier,blocking=r.str(),r.flag()
            kind=tag.removeprefix(P).removesuffix("ReadWriter")
            data={}
            if kind=="SpawnPlayerCutsceneAction":
                data.update(target=r.str(),fallback=position(r))
            elif kind=="EasingTranslationAction":
                data.update(seconds=float_field(r),ease_direction=r.u32(),ease_kind=r.u32(),
                            fallback=position(r),target=r.str())
            elif kind=="FollowPathAction":
                data.update(seconds=float_field(r),ease_direction=r.u32(),ease_kind=r.u32(),target=r.str())
            elif kind=="TeleportCutsceneAction":
                data.update(fallback=position(r),target=r.str())
            elif kind=="WaitCutsceneAction":
                data["seconds"]=float_field(r)
            elif kind in ("SetActiveCutsceneAction","SetVisibilityCutsceneAction"):
                data["flag"]=r.flag()
            elif kind=="PlaySFXCutsceneAction":
                r.expect(P+"SoundIDReadWriter")
                data["sound"]=r.str()
            elif kind=="PlayAnimationCutsceneAction":
                r.expect(P+"AnimationIDReadWriter")
                data.update(animation=r.str(),fallback_animation=r.str(),animation_cast=r.str(),
                            loop=r.u32())
            else:
                raise ParseError("unsupported action kind in this fixture")
            if identifier!=EMPTY and identifier not in casts:
                raise ParseError("action cast missing")
            if data.get("target",EMPTY)!=EMPTY and data["target"] not in casts:
                raise ParseError("action target missing")
            actions.append((kind,identifier,blocking,data))
        chapters.append((r.str(),actions))
    ready=r.flag()
    if r.pos!=len(buf):
        raise ParseError("trailing cutscene bytes")
    return casts,chapters,ready


def scene_position(data, name):
    # Scene objects have a typed render-priority field after the position.
    # This fixture demands a unique validated object name and position.
    hits=[]
    marker=bytes([len(name)])+name.encode()
    index=0
    while (offset:=data.find(marker,index))>=0:
        index=offset+len(marker)
        r=Reader(data)
        r.pos=index
        try:
            xyz=position(r)
            r.expect(P+"RenderPriorityIDReadWriter")
        except (ValueError,struct.error):
            continue
        hits.append(xyz)
    if len(hits)!=1:
        raise ParseError("expected a unique resolved scene object")
    return hits[0]


def run(a):
    files=get_many(a.archive,[SCENE,INTRO,CROWD,TROUBLE])
    cuts=[read_cutscene(files[k]) for k in (INTRO,CROWD,TROUBLE)]
    casts,chapters,ready=cuts[0]
    player_id,= [cid for cid,(name,_,slot) in casts.items() if name=="Player0" and slot==0]
    actions=[q for _,chapter in chapters for q in chapter]
    spawn_idx,=[i for i,(kind,cid,_,_) in enumerate(actions)
                 if kind=="SpawnPlayerCutsceneAction" and cid==player_id]
    travel_idx,=[i for i,(kind,cid,_,_) in enumerate(actions)
                  if kind=="EasingTranslationAction" and cid==player_id]
    spawn=actions[spawn_idx][3]
    travel=actions[travel_idx][3]
    spawn_name=casts[spawn["target"]][2]
    travel_name=casts[travel["target"]][2]
    spawn_xyz=scene_position(files[SCENE],spawn_name)
    travel_xyz=scene_position(files[SCENE],travel_name)
    if spawn_idx>=travel_idx or spawn_xyz!=(272,744,0) or travel_xyz!=(480+int(a.inject_mismatch),744,0):
        raise ParseError("solo authored intro spawn/translation mismatch")
    if abs(travel["seconds"]-.8)>1e-6 or spawn["fallback"]==spawn_xyz:
        raise ParseError("authored translation or cast override mismatch")
    waits=[v["seconds"] for kind,_,blocking,v in actions if kind=="WaitCutsceneAction" and blocking]
    if len(waits)!=6 or abs(sum(waits)-4.087)>1e-6:
        raise ParseError("authored blocking wait sequence mismatch")
    rows=dict(camera_blocks(files[SCENE]))["Camblock_Intro"]
    if rows[0].mask!=7 or not rows[0].start_active or abs(rows[0].delay-.3)>1e-6:
        raise ParseError("opening camera row zero mismatch")
    if rows[2].mask!=7 or not rows[2].start_active or rows[2].delay!=0 or rows[2].threshold!=0:
        raise ParseError("opening all-player combat row mismatch")
    print(f"PASS: intro {len(chapters)} chapters/{len(actions)} actions, player0 {spawn_xyz} -> {travel_xyz}, "
          f"authored ease {travel['seconds']:.2f} s, blocking waits total {sum(waits):.3f} s, "
          f"wait-until-players-ready={ready}; three cutscene assets parsed.")
    print("PASS: camera start row and first all-player zero-timeout combat row matched; no game launched.")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive",type=Path)
    p.add_argument("--inject-mismatch",action="store_true")
    try:
        run(p.parse_args())
    except (ValueError,OSError,EOFError,IndexError,KeyError,struct.error,zlib.error) as e:
        print(f"FAIL: {e}",file=sys.stderr)
        return 1
    return 0


if __name__=="__main__":
    sys.exit(main())
