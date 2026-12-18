"""Compile/test one private authored New York opening runtime.

The exercised case pins an admissible ordinary Bug Attack1/close-slot choice
and neutral, unblocked hits. It is not stock RNG parity or an Xbox capture.
Generated config and collision data stay in a private temporary directory.
"""
import argparse
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from recover_combat import get_many, read_anim
from pack_opening_terrain import ENTRY, build

HERO=b"/Animations/Players/Spiderman/Spiderman.zpbn"
BUG=b"/Animations/Enemies/Bug/BugRank01.zpbn"


def f(v):
    v=float(v)
    if not math.isfinite(v):
        raise ValueError("nonfinite authored field")
    s=format(v,".9g")
    return s+(".0" if "." not in s and "e" not in s else "")+"f"


def vector(v):
    x,y,z=v
    return "{"+",".join(f(k) for k in (x,y,z))+"}"


def rect(frames,key):
    result=[]
    for a in frames:
        boxes=a[key]
        if len(boxes)>1 and key=="attack_boxes":
            raise ValueError("not the controlled single-box ordinary clip")
        vals=boxes[0][0] if boxes else [0]*4
        if any(not isinstance(x,int) or not -500<x<500 for x in vals):
            raise ValueError("invalid authored rectangle")
        result.append("{"+",".join(map(str,vals))+"}")
    return "{"+",".join(result)+"}"


def clip(animations,name,combat=False):
    frames=animations[name]["frames"]
    if not 1<=len(frames)<=64:
        raise ValueError(f"unexpected clip length: {name}")
    times="{"+",".join(f(a["duration_s"]) for a in frames)+"}"
    values=f".count={len(frames)},.duration={times}"
    if combat:
        values+=f",.hurt={rect(frames,'hurt_boxes')},.attack={rect(frames,'attack_boxes')}"
    return "{"+values+"}"


def bounded_u16(value):
    if type(value) is not int or not 0 < value <= 65535:
        raise ValueError("invalid integral authored stat")
    return value


def generate(a):
    if not 0 < a.configuration.stat().st_size <= 65536:
        raise ValueError("invalid private configuration size")
    inject=getattr(a,"inject_mismatch",False)
    inject_enemy=getattr(a,"inject_enemy_mismatch",False)
    short_watchdog=getattr(a,"force_ko_watchdog",False)
    enemy_first=getattr(a,"enemy_first",False)
    data=json.loads(a.configuration.read_text())
    d=data["authored"]
    intro,wall,combat,block=(d[k] for k in ("intro","wall_bug","combat","camera_block"))
    hero=combat["heroes"]["Spider-Man"]
    clocks=combat["bug_attack_clocks"]
    if wall["actor"]!="BugTrooperMelee_020" or block["rows"][2]["delay_s"]!=0:
        raise ValueError("expected the true zero-timeout wall fight")
    if block["rows"][2]["known_actor"]!=wall["actor"] or wall["end_at_peak"]:
        raise ValueError("unexpected authored wall route")
    if type(wall["facing_right"]) is not bool:
        raise ValueError("invalid wall facing")
    player_hp=bounded_u16(combat["hero_starting_hp"])
    bug_hp=bounded_u16(combat["bug_max_hp_unscaled"])
    authored_damage=float(hero["light"]["damage"])
    if not authored_damage.is_integer():
        raise ValueError("fixture requires integral ordinary damage")
    damage=bounded_u16(int(authored_damage)+int(inject))
    assets=get_many(a.archive,[HERO,BUG,ENTRY])
    ha,_=read_anim(assets[HERO])
    ba,_=read_anim(assets[BUG])
    wall_clips=["",wall["pre_spawn_clip"],wall["post_spawn_clip"],"Jump","Jumpapex","Fall",wall["land_clip"]]
    ko_clips=["","Kd","Kdfall","Downbounce",wall["ko_clip"]]
    art=lambda names: "{"+",".join(f"[{i}]={clip(ba,n)}" for i,n in enumerate(names) if i)+"}"
    authored=(
        ".player_spawn="+vector(intro["player_spawn"])+
        ",.player_intro_destination="+vector(intro["player_intro_destination"])+
        ",.wall_bug_origin="+vector(wall["origin"])+
        ",.solo_walk_rate="+f(hero["walk"]["speed"])+
        ",.solo_walk_acceleration="+f(hero["walk"]["acceleration"])+
        ",.wall_launch_speed="+f(wall["jump_speed"])+
        ",.wall_horizontal="+f(wall["horizontal_degrees"])+
        ",.wall_vertical="+f(wall["elevation_degrees"])+
        ",.player_max_hp="+str(player_hp)+
        ",.bug_max_hp="+str(bug_hp)+
        ",.light_damage="+str(damage)+
        ",.camera_intro_seconds="+f(intro["camera_intro_seconds"])+
        ",.player_intro_seconds="+f(intro["player_intro_seconds"])+
        ",.intro_wait_seconds={"+",".join(f(k) for k in intro["blocking_wait_seconds"])+"}")
    bx,by,_=map(int,block["position"])
    x,y,w,h=map(int,block["instance_zone"])
    camera="{"+",".join(map(str,(bx+x,by+y,bx+x+w,by+y+h)))+",true,true,true}"
    raw=(
        "static const OpeningRuntimeConfig private_config = {\n"+
        ".authored={"+authored+"},\n"+
        ".wall={"+",".join([vector(wall["origin"]),f(wall["horizontal_degrees"]),f(wall["elevation_degrees"]),
            f(wall["jump_speed"]),f(wall["gravity_acceleration_setting"]),f(wall["gravity_max_speed_setting"]),
            f(wall["jump_peak_speed"]),str(wall["facing_right"]).lower(),"true"])+"},\n"+
        ".ko={150,0,200,800,-1800,0,"+f(.001 if short_watchdog else 5)+",.4f,.05f,true,true},\n"+
        ".combat_camera="+camera+",\n"+
        ".hero_body={-8,-8,16,16},.bug_body={-16,-8,32,16},\n"+
        ".hero_idle="+clip(ha,"Idle",True)+",.hero_light="+clip(ha,hero["light"]["motion"],True)+
        ",.hero_hurt="+clip(ha,"Hitstun",True)+",\n"+
        ".bug_idle="+clip(ba,"Idle",True)+",.bug_light="+clip(ba,combat["bug_template_representative_light"]["motion"],True)+
        ",.bug_hurt="+clip(ba,"Hitstun",True)+",\n"+
        ".wall_clips="+art(wall_clips)+",.ko_clips="+art(ko_clips)+",\n"+
        ".hero_depth=8,.bug_depth=8,.hero_strike_depth="+f(hero["light"]["depth"][1])+
        ",.bug_strike_depth="+f(combat["bug_template_representative_light"]["depth"][1])+",\n"+
        ".bug_speed=140,.bug_accel=1440,.bug_damage="+f(1 if inject_enemy else combat["bug_template_representative_light"]["damage"])+
        ",.enemy_pick_delay=1,.enemy_cooldown_first="+f(clocks["initial_cooldown_easy_normal_hard_s"][1])+
        ",.enemy_cooldown_after="+f(clocks["cooldown_easy_normal_hard_s"][1])+",\n"+
        ".enemy_reach=74,.player_reach=8,.hero_buffer_seconds=.0835f,.hurt_hero=.37f,.hurt_bug=.66f,\n"+
        ".freeze_hit=.10f,.push_strength=120,.push_decel=720,.intro_row_delay="+f(block["rows"][0]["delay_s"])+",.enemy_first_in_tie="+str(enemy_first).lower()+"};\n"+
        "static const unsigned char private_terrain[]={"+",".join(map(str,build(assets[ENTRY])))+"};\n")
    return raw


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive",type=Path)
    p.add_argument("configuration",type=Path,help="private normalized authored opening config")
    p.add_argument("--no-input",action="store_true")
    p.add_argument("--wrong-camera",action="store_true")
    p.add_argument("--sanitize",action="store_true")
    p.add_argument("--enemy-first",action="store_true",help="visit the Bug first in the controlled collision pass")
    p.add_argument("--inject-mismatch",action="store_true",help="alter hero damage to require test failure")
    p.add_argument("--inject-enemy-mismatch",action="store_true",help="alter the reciprocal hit; test must fail")
    p.add_argument("--force-ko-watchdog",action="store_true",help="force the fallback; fixture must fail")
    a=p.parse_args()
    here=Path(__file__).resolve().parent
    try:
        spec=generate(a)
        with tempfile.TemporaryDirectory(prefix="mci-opening-") as d:
            out=Path(d)
            (out/"opening_private_config.inc").write_text(spec)
            exe=out/"opening"
            argv=[os.environ.get("CC","cc"),"-std=c99","-Wall","-Wextra","-Werror",
                  "-pedantic",f"-I{out}"]
            if a.sanitize:
                argv+=["-fsanitize=address,undefined"]
            argv.extend(str(here/f) for f in ("opening_runtime.c","opening_terrain.c","wall_bug_spawn.c",
                                             "bug_ko.c","opening_runtime_test.c"))
            subprocess.run([*argv,"-lm","-o",str(exe)],check=True)
            subprocess.run([str(exe)]+(["--wrong-camera"] if a.wrong_camera else ["--no-input"] if a.no_input else []),check=True)
        return 0
    except (ValueError,OSError,KeyError,IndexError,subprocess.CalledProcessError) as e:
        print(f"FAIL: {e}",file=sys.stderr)
        return 1


if __name__=="__main__":
    sys.exit(main())
