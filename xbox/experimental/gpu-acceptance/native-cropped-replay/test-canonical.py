#!/usr/bin/env python3
"""Tests exercise cross-role legacy alias and byte-exact reuse without a GPU."""
from pathlib import Path
import runpy
x=runpy.run_path(Path(__file__).with_name("canonical-pair.py"))
header,frame,tex=(x[k]for k in ("HEADER","FRAME","TEX"))
pack=x["canonical"];verify=x["verify"];parse=x["parse"]
def nope(f,*a):
    try:f(*a)
    except ValueError:return
    raise AssertionError("negative accepted")
def raw(role,x0=0):
    # Same legacy IDs in both roles. ID1 content differs after the role
    # transition; ID2 is truly identical. This is the observed failure shape.
    a=bytearray(header.pack(x["MAGIC"],x["LOCAL"],4,role))
    rgba=bytes(400*240*4);crc=x["crc32"](rgba)
    for i in range(4):
        a.extend(frame.pack(10+i,2,1,2,0,0,crc,crc))
        a.extend((1).to_bytes(4,"little")+bytes(56))
        a.extend((2).to_bytes(4,"little")+bytes(56))
        a.extend(bytes(1024))
        for handle,pix in ((1,bytes([role+x0])*64),(2,b"\x8a"*64)):
            a.extend(tex.pack(handle,8,8,0x0b,len(pix),x["crc32"](pix))+pix)
        a.extend(rgba+rgba)
    return bytes(a)
left,right=raw(2),raw(3)
nope(verify,[left,right])
bundle,proof=pack([left,right]);assert verify(bundle)==proof and proof["global_identities"]==3
assert proof["roles"][3][0]==(10,4096,4096,12288)
a,b=[parse(z,k,x["BUNDLE"])[1][0]for z,k in zip(bundle,(2,3),strict=True)]
assert a.textures[0].handle!=b.textures[0].handle and a.textures[1].handle==b.textures[1].handle
assert a.draws[4:60]==b.draws[4:60] and a.rgba==b.rgba and a.depth==b.depth
other,_=pack([left,raw(3,7)])
nope(verify,[bundle[0],other[1]])
# Re-bind one valid local texture with a globally used different handle.
# Transport CRC is still valid. Exact identity verification must reject.
q=bytearray(bundle[1])
draw_start=header.size+x["TAG"]+frame.size
tex_start=draw_start+2*60+1024
struct=x["DRAW_ID"]
struct.pack_into(q,draw_start,a.textures[0].handle)
struct.pack_into(q,tex_start,a.textures[0].handle)
nope(verify,[bundle[0],bytes(q)])
print("capsule: legacy aliases excluded, exact immutable cross-role reuse, mismatched pair/exact-content conflict refused")
