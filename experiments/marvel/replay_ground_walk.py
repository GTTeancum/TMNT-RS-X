"""Check unobstructed ground walking using owned hero and scene data.

No body/world collisions, camera scrolling, or live game inputs are modeled.
"""
import argparse
import ctypes as C
from fractions import Fraction as Q
import json
from pathlib import Path
import sys
import struct

from recover_combat import ParseError, Reader, get_many, markers

def walk_fields(character):
    import math
    out=[]
    for m in markers(character,'AnimationIDReadWriter'):
        if m.start()<4: continue
        r=Reader(character);r.pos=m.start()-4
        try:
            acc=r.unpack('<f');r.expect('ParisSerializer.AnimationIDReadWriter');walk=r.str()
            r.expect('ParisSerializer.AnimationIDReadWriter');end=r.str()
            speed=r.unpack('<f');r.expect('ParisSerializer.AnimationIDReadWriter');start=r.str()
            r.expect('ParisSerializer.SoundIDReadWriter');r.str()
            if not walk or not all(math.isfinite(v) and 0<v<20000 for v in (speed,acc)):continue
            out.append(dict(speed=speed,acceleration=acc,walk=walk,walk_start=start,walk_end=end))
        except (ParseError,ValueError):
            continue
    if len(out)!=1:raise ParseError(f'expected one walk record, got {len(out)}')
    return out[0]

def scene_actor_anchors(scene):
    import math,struct
    targets={'PlayerSpawnPointReadWriter':'PlayerSpawner','EnemyReadWriter':'BugTrooperMelee_001'}
    hits={}
    for typ,required in targets.items():
        vals=[]
        for m in markers(scene,typ):
            p=m.end()
            end=p+struct.unpack_from('<I',scene,p)[0]
            if not p+4<=end<=len(scene):raise ParseError('invalid scene actor length')
            r=Reader(scene[p+4:end]);r.str()  # ParisObject instance properties.
            if r.u32()!=0:continue  # Minimal reader does not walk nested child records.
            gid=r.str();name=r.str()
            if name!=required:continue
            xyz=tuple(r.unpack('<f') for _ in range(3))
            r.expect('ParisSerializer.RenderPriorityIDReadWriter');r.str();active=r.flag()
            if not active or not all(math.isfinite(v) for v in xyz):raise ParseError(f'bad anchor {required}')
            vals.append(dict(position=xyz,id=gid))
        if len(vals)!=1:raise ParseError(f'expected one {required}, got {len(vals)}')
        hits[required]=vals[0]
    return hits

SPIDER = b"/Characters/Spiderman.zpbn"
CAP = b"/Characters/CaptainAmerica.zpbn"
SCENE = b"/Level/Scene2d/Level01/Level01.zpbn"


def movement_settings(archive):
    data = get_many(archive, [SPIDER, CAP, SCENE])
    return [walk_fields(data[p]) for p in (SPIDER, CAP)], scene_actor_anchors(data[SCENE])


class Walker(C.Structure):
    _fields_ = [("x", C.c_float), ("velocity", C.c_float)]


def run(a):
    if not 0 < a.fixture.stat().st_size <= 1024 * 1024:
        raise ParseError("invalid private fixture size")
    config, anchors = movement_settings(a.archive)
    scene_x, scene_y, _ = anchors["PlayerSpawner"]["position"]
    bx, by, _ = anchors["BugTrooperMelee_001"]["position"]
    if scene_y != by or scene_x >= bx:
        raise ParseError("unexpected fixture lane")
    data = json.loads(a.fixture.read_text())
    spider, bug = data["spider"], data["bug"]
    clip = spider["attack"]["normal"]["start"]
    [rect] = [r for f in spider["animations"][clip]["frames"] for r, _ in f["attack_boxes"]]
    hurt_x = bug["animations"]["Idle"]["frames"][0]["hurt_boxes"][0][0][0]
    # Pick a one-dimensional stop line slightly inside Spider's measured hit
    # candidate. Both walkers use the same stop line, not a Cap damage claim.
    in_reach = bx + hurt_x - rect[0] - rect[2] + 1
    native = C.CDLL(str(a.library.resolve())).marvel_walk_step
    native.argtypes = [C.POINTER(Walker), C.c_int, C.c_float, C.c_float, C.c_float]
    native.restype = C.c_bool
    for idx, c in enumerate(config):
        speed, acceleration = c["speed"], c["acceleration"]
        tick_delta = Q(acceleration) / 60
        x, v = Q(scene_x), Q(0)
        walker = Walker(scene_x, 0)
        ticks = 0
        for direction in (1, 0):
            for _ in range(240):
                if direction == 1 and x >= in_reach or direction == 0 and v == 0:
                    break
                v = min(Q(speed), v + tick_delta) if direction else max(Q(0), v - tick_delta)
                x += v / 60
                if not native(C.byref(walker), direction, speed, acceleration, 1/60):
                    raise ParseError("native walk refused a valid step")
                expected = float(x) + (1.0 if a.inject_mismatch else 0.0)
                if abs(walker.x - expected) > 0.002 or abs(walker.velocity - float(v)) > 0.002:
                    raise ParseError("native walk differs from rational independent reference")
                ticks += 1
            else:
                raise ParseError("fixture did not reach the line or finish braking")
        if not in_reach <= walker.x < bx or abs(walker.velocity) > 0.002:
            raise ParseError("walking through the stop line or actor center")
        print(f"PASS: hero slot {idx + 1}, {ticks} walk/stop ticks, stopped at x={walker.x:.3f}.")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ("archive", "fixture", "library"):
        p.add_argument(key, type=Path)
    p.add_argument("--inject-mismatch", action="store_true")
    try:
        run(p.parse_args())
    except (OSError, EOFError, KeyError, ValueError, TypeError, struct.error) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
