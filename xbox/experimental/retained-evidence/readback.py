"""Join passed native untimed TCR2 captures to exact ordinary display commits.

Does not launch xemu, read guest memory, mount a disk, drive input, or time a
render. Provenance and independent optical acquisition are separate receipts.
SPDX-License-Identifier: GPL-3.0-or-later
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import sys

from stage_observer_api import role_plan  # source-only grammar adapter

NATIVE = b"TMNXTILE|v2|"
TAP = b"TMNXTAP|v1|"
INT = re.compile(rb"-?(0|[1-9][0-9]{0,9})\Z")
LIMIT = 32 * 1024 * 1024
SPEC = {
    (NATIVE,b"closed"): "role part frame ok draws textures bytes",
    (TAP,b"armed"): "role stage gate wave frame present",
    (TAP,b"observed"): "role part stamp render stage gate wave frame present gpu live enemies hp cam hold_ms",
    (TAP,b"end"): "role part stamp present",
}


def need(x, why):
    if not x:
        raise ValueError(why)


def fields(prefix, line):
    operation, *parts = line[len(prefix):].split(b"|")
    if operation==b"fault":
        raise ValueError("native untimed proof fault")
    expect = SPEC.get((prefix,operation),"").split()
    need(expect and len(parts)==len(expect), "unknown/incomplete capture record")
    z = {}
    for key, part in zip(expect,parts):
        k, sep, v = part.partition(b"=")
        need(sep and k==key.encode() and INT.fullmatch(v), "unstable/duplicated wire field")
        z[key]=int(v)
        need(-(1<<31)<=z[key]<(1<<32), "numeric field exceeds native ABI")
    return operation,z


def take(data, plan, sha):
    need(type(data) is bytes and 0 < len(data) <= 64*1024*1024, "bounded exact serial required")
    need(sha==hashlib.sha256(data).hexdigest(), "not the closed serial from acquisition")
    need(type(plan) is list, "explicit role plan required")
    role_plan(plan)
    wanted = {r["role"]:r for r in plan}
    captures = {}
    priorRole, lastStamp, lastPresent, lastRender = None,0,0,0
    active = None
    pending = None
    held = None
    done = set()
    for no,p in enumerate(data.splitlines(keepends=True),1):
        if b"TMNXTILE|" not in p and b"TMNXTAP|" not in p:
            continue
        need(p.endswith(b"\n"), f"incomplete proof line {no}")
        line=p.rstrip(b"\r\n")
        prefix=NATIVE if line.startswith(NATIVE) else TAP
        need(line.startswith(prefix) and line.count(b"TMNXTILE|")+line.count(b"TMNXTAP|")==1,
             f"wrong, repeated or spliced record at line {no}")
        op,d=fields(prefix,line)
        role=d.get("role")
        need(role in wanted,"unregistered observed opportunity")
        r=wanted[role]
        if op==b"armed":
            need(not active and not pending and not held and role not in captures and
                 all(j in done for j in r["requires"]), "unexpected/resumed arm identity")
            need(d["stage"]==r["stage"] and (r["gate"]==-2 or d["gate"]==r["gate"]) and
                 (r["wave"]==-2 or d["wave"]==r["wave"]) and d["frame"]>=0 and d["present"]>lastPresent,
                 "arm escaped original preregistered scene")
            captures[role]={"armed":d, "parts":[]}
            active=role
            priorRole = d
        elif op==b"closed":
            need(active==role and not pending and not held and d["ok"]==1, "unexpected or failed capture")
            need(d["part"]==len(captures[role]["parts"])+1 and d["part"]<=r["count"] and
                 lastRender<d["frame"] and (d["part"]==1 or d["frame"]==lastRender+1) and
                 0<d["draws"]<=8192 and 0<=d["textures"]<=384 and 768000 <= d["bytes"]<=LIMIT,
                 "gap in TCR2 burst, invalid counters or truncated planes")
            pending=d
        elif op==b"observed":
            need(active==role and pending and not held and d["part"]==pending["part"]
                 and d["render"]==pending["frame"] and d["stamp"]==lastStamp+1,
                 "scene is not the just-closed TCR2 capture")
            need(d["stage"]==priorRole["stage"] and d["gate"]==priorRole["gate"] and
                 d["wave"]==priorRole["wave"] and d["frame"]==priorRole["frame"]+1 and
                 d["present"]==priorRole["present"]+1 and d["gpu"] in (0,1) and d["live"]==1 and
                 d["hp"]>0 and r["minEnemies"]<=d["enemies"]<=r["maxEnemies"],
                 "capture missed a native game/present or left the specified active window")
            if d["part"]>1:
                need(abs(d["cam"]-priorRole["cam"])>=r["minimumCameraStep"], "planned camera movement absent")
            need(d["hold_ms"]==0 or (d["hold_ms"]==1200 and d["part"]==r["count"]),
                 "unexpected optical aperture")
            lastStamp,lastPresent,lastRender=d["stamp"],d["present"],d["render"]
            captures[role]["parts"].append({"native_close":pending,"scene_commit":d,
                                             "untimed":True, "external_optical_bound":False})
            pending=None
            priorRole=d
            if d["part"]==r["count"]:
                if d["hold_ms"]:
                    held=d
                else:
                    active=None
                    done.add(role)
        elif op==b"end":
            need(held is not None and active==role and
                 all(d[k]==held[k] for k in ("role","part","stamp","present")), "foreign optical aperture end")
            captures[role]["parts"][-1]["untimed_aperture_closed"]=True
            held=active=None
            done.add(role)
    need(not active and not pending and not held, "capture or optical interval left unclosed")
    return {"scope":"ordinary native frames under separate untimed source-only observer",
            "serial_sha256":sha,"completed":sorted(done),"missing":sorted(set(wanted)-done),
            "roles":captures,"archive_cpu_timing_used":False,"have_independent_physical_pixels":False,
            "timing_valid":False,"stock_speed":None}


def bind_files(report, local):
    for role,c in report["roles"].items():
        for r in c["parts"]:
            n=r["native_close"]
            file=local/f"tmnt-tile-{role}{n['part']}.bin"
            need(file.is_file() and not file.is_symlink(), "missing direct TCR2 disk readback")
            with file.open("rb") as stream:
                stamp=stream.read(12)
                need(len(stamp)==12 and struct.unpack("<III",stamp)==(0x31524354,2,n["frame"]),
                     "wrong binary stream header or native render ordinal")
                h=hashlib.sha256(stamp);size=len(stamp)
                tail=b""
                while (part:=stream.read(1<<20)):
                    size+=len(part);need(size<=n["bytes"],"readback longer than closed stream")
                    tail=(tail+part)[-16:]
                    h.update(part)
            need(size==n["bytes"] and len(tail)==16, "truncated recorded native frame")
            need(struct.unpack("<4I",tail)==(6,n["draws"],n["textures"],1), "bad final native stream trailer")
            r["raw_tcr2_sha256"]=h.hexdigest()
    return report


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("serial",type=Path);p.add_argument("plan",type=Path)
    p.add_argument("--serial-sha",required=True);p.add_argument("--plan-sha",required=True)
    p.add_argument("--verified-readback",type=Path)
    a=p.parse_args()
    try:
        raw=a.plan.read_bytes()
        need(len(raw)<=16384 and hashlib.sha256(raw).hexdigest()==a.plan_sha,"role plan changed")
        with a.serial.open("rb") as f:
            data=f.read(64*1024*1024+1)
        r=take(data,json.loads(raw),a.serial_sha)
        if a.verified_readback:
            bind_files(r,a.verified_readback)
        print(json.dumps(r,indent=2,sort_keys=True))
    except (ValueError, OSError) as e:
        print(f"UNCERTIFIED UNTIMED READBACK: {e}",file=sys.stderr)
        return 2
    return 3 if r["missing"] else 0

if __name__=="__main__":
    sys.exit(main())
