#!/usr/bin/env python3
"""Stage PASSIVE observer hooks in a pinned perf.c. No build or game launch."""
import argparse
import hashlib
import json
from pathlib import Path

THIS = Path(__file__).resolve().parent
PIN = "e3c53fa8de70c81d72d4b85e90dfa13c578c613d04513349a50e47ee20a7d640"
FIELDS = {"role", "count", "stage", "gate", "wave", "minEnemies", "maxEnemies",
          "stable", "minimumCameraStep", "requires"}
RANGES = {"role": (1, 3), "count": (1, 4), "stage": (1, 10000), "gate": (-2, 10000),
          "wave": (-2, 10000), "minEnemies": (0, 256), "maxEnemies": (0, 256),
          "stable": (2, 8), "minimumCameraStep": (0, 40000)}

def plan(src):
    if type(src) is not list or not 1 <= len(src) <= 3:
        raise ValueError("choose one to three explicit untimed roles")
    out = []
    roles = set()
    for r in src:
        if type(r) is not dict or set(r) != FIELDS:
            raise ValueError("invalid role fields")
        for k,(a,b) in RANGES.items():
            if type(r[k]) is not int or not a <= r[k] <= b:
                raise ValueError("role value outside test bound")
        deps = r["requires"]
        if (type(deps) is not list or any(type(j) is not int for j in deps)
                or len(deps)!=len(set(deps)) or not set(deps) <= roles
                or r["role"] in roles or r["minEnemies"] > r["maxEnemies"]):
            raise ValueError("duplicate role, impossible dependency or enemy range")
        fields = {k:r[k] for k in RANGES}
        fields["afterRoles"] = sum(1 << j for j in deps)
        out.append("{" + ",".join(f".{name}={value}" for name,value in fields.items()) + "}")
        roles.add(r["role"])
    return ",\n".join(out)

def exactly(s,a,b):
    if s.count(a)!=1:
        raise ValueError("unreviewed perf source anchor: " + a)
    return s.replace(a,b,1)

def stage(path, source_plan, out):
    raw=path.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=PIN:
        raise ValueError("unreviewed passive perf donor")
    f=source_plan.read_bytes()
    if len(f)>16384:
        raise ValueError("oversized role plan")
    rules=plan(json.loads(f))
    base=raw.decode("utf-8")
    if "void wbFlushMeter(void){dump();}" not in base or "if(wbBusyWindow())ui=0;" not in base:
        raise ValueError("original linked passive witness functions missing")
    base=exactly(base,'#include "whole-api.h"','#include "whole-api.h"\n#include "tile-evidence.inl"')
    line='  ++disp;ui=last?us(display-last):0;scan=us(ready-begin);flip=us(display-ready);last=display;page=gpu;'
    base=exactly(base,line,line+"\n  tmnxTapObservedCommit(disp,gpu);")
    line='  lastFrameDisp=disp;prev=a;'
    base=exactly(base,line,line+"\n  tmnxTapObservedScene((TmnTapScene){frame,disp,stage,count,gate,wave,hp,cam,live!=0});")
    patch=(THIS/"tile-evidence.inl").read_text().replace("/*ROLE_LIST*/",rules)
    out.mkdir(mode=0o700)
    (out/"tap.h").write_bytes((THIS/"tap.h").read_bytes())
    (out/"tile-evidence.inl").write_text(patch)
    (out/"perf.c").write_text(base)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("perf",type=Path);p.add_argument("plan",type=Path);p.add_argument("new",type=Path)
    a=p.parse_args()
    stage(a.perf,a.plan,a.new)

if __name__=="__main__":
    main()
