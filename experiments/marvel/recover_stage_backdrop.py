"""Recover private fixed-camera pixels for the first New York fixture.

This does not reproduce retail camera motion or the full stage compositor.
The output is owner-supplied game art. Never commit or redistribute it.
"""
import argparse
import os
from pathlib import Path
import struct
import sys

from recover_combat import ParseError, Reader, get_many, markers
from recover_idle import crop_rgba, read_zxnb_entries

W, H = 480, 270
SCENE = b"/Level/Scene2d/Level01/Level01.zpbn"
ART = b"/Level/Scene2d/Level01/Level01Art.zpbn"

def first_ground(scene):
    import struct
    picked=[]
    for mark in markers(scene,'TextureGameObjectReadWriter'):
        p=mark.end()
        end=p+struct.unpack_from('<I',scene,p)[0]
        if not p+4<=end<=len(scene): raise ParseError('bad texture object record size')
        r=Reader(scene[p+4:end]); r.str()
        if r.u32()!=0: raise ParseError('texture node with children is unsupported')
        r.str(); name=r.str()
        xyz=tuple(r.unpack('<f') for _ in range(3))
        r.expect('ParisSerializer.RenderPriorityIDReadWriter'); priority=r.str()
        active=r.flag()
        crop=tuple(r.unpack('<f') for _ in range(4))
        hf=r.flag()
        origin=tuple(r.unpack('<f') for _ in range(2))
        parallax=tuple(r.unpack('<f') for _ in range(2))
        rotation=r.unpack('<f')
        rgba=tuple(r.take(4)); path=r.str()
        trans=r.flag(); r.take(4); vf=r.flag()
        if r.pos!=len(r.data): raise ParseError('texture node trailing data')
        if name=='Ground01':
            picked.append(dict(xyz=xyz, path=path, priority=priority, active=active,
                               crop=crop, origin=origin, parallax=parallax,
                               rotation=rotation, rgba=rgba, flips=(hf,vf), trans=trans))
    if len(picked)!=1: raise ParseError('expected exactly one Ground01 per scene')
    return picked[0]

def first_camera(scene):
    found = []
    for marker in markers(scene, "CameraBlockTriggerReadWriter"):
        p = marker.end()
        end = p + struct.unpack_from("<I", scene, p)[0]
        if not p + 4 <= end <= len(scene):
            raise ParseError("invalid camera object size")
        r = Reader(scene[p+4:end])
        r.str()
        if r.u32():
            raise ParseError("unexpected camera children")
        r.str()
        name = r.str()
        xyz = tuple(r.unpack("<f") for _ in range(3))
        if name == "Camblock_Intro":
            found.append(xyz)
    if len(found) != 1:
        raise ParseError("expected one first encounter camera block")
    return found[0]


def recover(archive):
    scenes = get_many(archive, [SCENE, ART])
    ground = first_ground(scenes[ART])
    if ground != first_ground(scenes[SCENE]):
        raise ParseError("ground differs across the two authored scene layers")
    if (not ground["active"] or any(ground["crop"]) or any(ground["origin"])
            or any(ground["parallax"]) or ground["rotation"] or any(ground["flips"])
            or ground["rgba"] != (255, 255, 255, 255) or ground["xyz"][2]):
        raise ParseError("unexpected static ground transform")
    camera = first_camera(scenes[SCENE])
    if camera[2]:
        raise ParseError("expected a flat fixed-camera anchor")
    key = ("/Content/" + ground["path"].replace("\\", "/") + ".zxnb").encode()
    tex = read_zxnb_entries(archive, {key})[key]
    x = int(camera[0] - ground["xyz"][0])
    y = int(camera[1] - ground["xyz"][1])
    w, h, raw = crop_rgba(tex, (x, y, W, H), None, 0)
    if set(raw[3::4]) != {255}:
        raise ParseError("first encounter ground crop is not fully opaque")
    return w, h, raw


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    p.add_argument("private_output", type=Path)
    a = p.parse_args()
    try:
        if a.private_output.exists() or a.private_output.is_symlink():
            raise FileExistsError("refusing to overwrite an existing output")
        out = a.private_output.resolve()
        if any(((d / ".git").is_file() or (d / ".git" / "HEAD").is_file())
               for d in (out.parent, *out.parent.parents)):
            raise ValueError("output must stay outside Git worktrees")
        w, h, raw = recover(a.archive)
        with os.fdopen(os.open(out, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600), "wb") as f:
            f.write(struct.pack("<4sHH", b"MVG1", w, h))
            f.write(raw)
        print(f"PASS: recovered private fixed-camera Stage01 crop ({w}x{h}).")
    except (OSError, EOFError, TypeError, ValueError, KeyError, struct.error) as e:
        print(f"FAIL: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
