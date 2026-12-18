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
from normalize_opening import SCENE, actor
from recover_bug_block import block_fields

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
    continuation=getattr(a,"continue_to_row6",False) or getattr(a,"continuation_dual",False)
    full=getattr(a,"full_block",False)
    continuation=continuation or full
    guarding=getattr(a,"guard_demo",False) or getattr(a,"guard_equal",False)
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
    assets=get_many(a.archive,[HERO,BUG,ENTRY]+([SCENE] if guarding else []))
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
    more=""
    if continuation:
        tail=d["continuation"]
        dialogue=tail["passive_dialogue"]
        a4,a6=(tail["drop_bugs"][k] for k in ("4","6"))
        records=block["rows"]
        if (a4["actor"],a6["actor"])!=("BugTrooperMelee_001","BugTrooperMelee_004"):
            raise ValueError("distinct initial solo drop actors are required")
        if dialogue["row"]!=3 or any(dialogue["flags"][flag] for flag in
                 ("block_wave_completion","takeover_camera","send_cutscene_lock","hide_bodies","pause_player_ko")):
            raise ValueError("unknown passive row3 control or camera behavior")
        if tuple(records[i]["tier_mask"] for i in (4,5,6))!=(1,6,1) or abs(records[4]["delay_s"]-2.5)>1e-6:
            raise ValueError("unexpected row4/5/6 admission behavior")
        if any(x["spawn_sequence"]["name"]!="Dropin_NoWait" or type(x["facing_right"]) is not bool
               for x in (a4,a6)):
            raise ValueError("invalid authored no-wait drop")
        if a4["animations"]["fall"]!=a6["animations"]["fall"] or a4["animations"]["land"]!=a6["animations"]["land"]:
            raise ValueError("unequal drop clip policies in shared fixture")
        more=(
            ",.continue_after_wall=true,.drop_camera_height=270"+
            ",.drop_fall="+clip(ba,a4["animations"]["fall"],True)+
            ",.drop_land="+clip(ba,a4["animations"]["land"],True)+
            ",.drop_origin={"+vector(a4["origin"])+","+vector(a6["origin"])+"}"+
            ",.drop_hp={"+str(bounded_u16(a4["max_hp_unscaled"]))+","+str(bounded_u16(a6["max_hp_unscaled"]))+"}"+
            ",.drop_face_left={"+str(not a4["facing_right"]).lower()+","+str(not a6["facing_right"]).lower()+"}"+
            ",.row4_timeout="+f(records[4]["delay_s"])+",.row6_timeout="+f(records[6]["delay_s"])+
            ",.passive_voice_wait="+f(dialogue["wait_s"]))
    if full:
        full_data=d["full_block"]
        gate=full_data["camera_gate"]
        if gate["never_unlock"] or gate["final_timeout_enabled"] or gate["final_blocker_threshold"]!=0:
            raise ValueError("unsupported final camera policy")
        if (full_data["terrain"]["magic"],full_data["terrain"]["cols"],
            full_data["terrain"]["encoded_size_bytes"])!=("MVQ3",80,976) or block["rows"][13]["delay_s"]!=0:
            raise ValueError("unsupported full local corridor/threshold")
        late=[full_data["actors_by_row"][str(i)] for i in (8,12,13)]
        names=("BugTrooperMelee_013","BugTrooperMelee_044","BugTrooperMelee_045")
        if tuple(a["actor"] for a in late)!=names or len({a["actor_id"] for a in late})!=3:
            raise ValueError("distinct late authored actors are required")
        def late_settings(index, a):
            spec=a["spawn_sequence"]
            allowed=["SpawnTrigger","FallFromDropPosition","JumpToPosition"] if index==0 else ["SpawnTrigger","JumpToPosition"]
            if [x["kind"] for x in spec["actions"]]!=allowed:
                raise ValueError("unknown late spawn sequence")
            j=spec["actions"][-1]
            if j["end_at_peak"] or type(a["facing_right"]) is not bool:
                raise ValueError("invalid late body/orientation data")
            return "{"+",".join([
                "MARVEL_LATE_DROP_BOUNCE" if index==0 else "MARVEL_LATE_HOP","270",
                f(j["vertical_degrees"]),f(j["horizontal_degrees"]),f(j["speed"]),
                f(wall["gravity_acceleration_setting"]),f(wall["gravity_max_speed_setting"]),
                f(wall["jump_peak_speed"]),"true"])+"}"
        more+=(",.continue_until_unlock=true,.camera_never_unlock=false"+
               ",.late_origin={"+",".join(vector(e["origin"]) for e in late)+"}"+
               ",.late_hp={"+",".join(str(bounded_u16(e["max_hp_unscaled"])) for e in late)+"}"+
               ",.late_face_left={"+",".join(str(not e["facing_right"]).lower() for e in late)+"}"+
               ",.late_cfg={"+",".join(late_settings(i,e) for i,e in enumerate(late))+"}"+
               ",.row12_timeout="+f(block["rows"][12]["delay_s"]))
    if guarding:
        block_frames=ba["Block"]["frames"]
        shield=[]
        for frame in block_frames:
            [box]=[shape for shape,name in frame["hurt_boxes"] if name=="ShieldBox"]
            if len(box)!=4 or any(type(x) is not int or not -500<x<500 for x in box):
                raise ValueError("invalid authored ShieldBox")
            shield.append("{"+",".join(map(str,box))+"}")
        raw=assets[SCENE]
        defs=[block_fields(actor(raw,"EnemyReadWriter",name)[-1]) for name in
              ("BugTrooperMelee_020","BugTrooperMelee_001","BugTrooperMelee_004")]
        gate=defs[0]
        if any(q!=gate for q in defs[1:]) or gate["incoming_even_unblockable"] or gate["shield_block"]!=0:
            raise ValueError("unknown guard policy in controlled opening")
        guard_roll=".05" if getattr(a,"guard_demo",False) else format(gate["incoming_chance"],".17g")
        opts=",".join(f(gate[k]) for k in
                      ("duration","preventive_period","incoming_chance","preventive_chance","incoming_max_distance"))
        more+=(",.enable_reactive_guard=true,.reactive_guard_draw="+guard_roll+
               ",.guard={"+opts+"},.bug_guard_clip="+clip(ba,"Block",True)+
               ",.bug_shield={"+",".join(shield)+"}")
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
        ".freeze_hit=.10f,.push_strength=120,.push_decel=720,.intro_row_delay="+f(block["rows"][0]["delay_s"])+",.enemy_first_in_tie="+str(enemy_first).lower()+more+"};\n"+
        "static const unsigned char private_terrain[]={"+",".join(map(str,build(assets[ENTRY],ko_corridor=full)))+"};\n")
    return raw


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive",type=Path)
    p.add_argument("configuration",type=Path,help="private normalized authored opening config")
    p.add_argument("--no-input",action="store_true")
    p.add_argument("--wrong-camera",action="store_true")
    p.add_argument("--guard-demo",action="store_true")
    p.add_argument("--guard-equal",action="store_true")
    p.add_argument("--continue-to-row6",action="store_true")
    p.add_argument("--full-block",action="store_true")
    p.add_argument("--never-unlock",action="store_true",help="verify the terminal wave cannot override camera lock")
    p.add_argument("--continuation-dual",action="store_true")
    p.add_argument("--sanitize",action="store_true")
    p.add_argument("--enemy-first",action="store_true",help="visit the Bug first in the controlled collision pass")
    p.add_argument("--inject-mismatch",action="store_true",help="alter hero damage to require test failure")
    p.add_argument("--inject-enemy-mismatch",action="store_true",help="alter the reciprocal hit; test must fail")
    p.add_argument("--force-ko-watchdog",action="store_true",help="force the fallback; fixture must fail")
    a=p.parse_args()
    if a.never_unlock and not a.full_block:
        p.error("--never-unlock requires --full-block")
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
                                             "bug_ko.c","bug_block.c","late_bug_spawn.c","opening_runtime_test.c"))
            subprocess.run([*argv,"-lm","-o",str(exe)],check=True)
            subprocess.run([str(exe)]+(["--never-unlock" if a.never_unlock else "--full-block"] if a.full_block else ["--guard-demo"] if a.guard_demo else ["--wrong-camera"] if a.wrong_camera else ["--no-input"] if a.no_input else ["--continuation-dual"] if a.continuation_dual else ["--continuation"] if a.continue_to_row6 else []),check=True)
        return 0
    except (ValueError,OSError,KeyError,IndexError,subprocess.CalledProcessError) as e:
        print(f"FAIL: {e}",file=sys.stderr)
        return 1


if __name__=="__main__":
    sys.exit(main())
