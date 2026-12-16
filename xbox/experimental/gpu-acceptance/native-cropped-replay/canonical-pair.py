#!/usr/bin/env python3
"""Private proof-wire pack/verify. Original source payloads stay private."""
import argparse
from collections import defaultdict
from dataclasses import dataclass
from hashlib import sha256
from pathlib import Path
import struct
from zlib import crc32

MAGIC=0x31475250
LOCAL=1
BUNDLE=2
HEADER=struct.Struct("<4I")
FRAME=struct.Struct("<8I")
DRAW_ID=struct.Struct("<I")
TEX=struct.Struct("<6I")
PIX=400*240
DRAW_LEN=60
N=4
ROLES=(2,3)
K=128
CAP=6<<20
MAX_BYTES=48<<20
TAG=16
def require(ok, message):
    if not ok:
        raise ValueError(message)
def page(n):return (n+4095)&~4095

@dataclass(frozen=True)
class Texture:
    handle: int
    w: int
    h: int
    fmt: int
    pixels: bytes
    def key(self):
        return (self.w,self.h,self.fmt,len(self.pixels),sha256(self.pixels).digest())
    def encode(self):
        return TEX.pack(self.handle,self.w,self.h,self.fmt,len(self.pixels),crc32(self.pixels))+self.pixels

@dataclass
class Frame:
    header: tuple
    draws: bytes
    palettes: bytes
    textures: list
    rgba: bytes
    depth: bytes
    def encode(self):
        return (FRAME.pack(*self.header)+self.draws+self.palettes+
                b"".join(t.encode() for t in self.textures)+self.rgba+self.depth)

def parse(blob,role,version):
    require(HEADER.size<=len(blob)<=MAX_BYTES,"unsafe proof extent")
    off=0
    def get(n):
        nonlocal off
        require(0<=n<=len(blob)-off,"truncated wire bytes")
        ret=blob[off:off+n];off+=n
        return ret
    require(HEADER.unpack(get(HEADER.size))==(MAGIC,version,N,role),"wrong capsule version/role")
    tag=get(TAG)if version==BUNDLE else b""
    if version==BUNDLE:require(any(tag),"missing bundle signature")
    frames=[]
    for _ in range(N):
        hdr=FRAME.unpack(get(FRAME.size))
        frame,nd,np,nt,clear,z,cc,zc=hdr
        require((not frames or frame==frames[-1].header[0]+1) and 1<=nd<=224 and 0<=np<=160 and
                1<=nt<=K and z<=0xffffff,"invalid frame extent/order")
        draws=get(nd*DRAW_LEN);pals=get(np*1024)
        ts=[];ids=set();total=0
        for _ in range(nt):
            k,w,h,fmt,sz,cs=TEX.unpack(get(TEX.size))
            require(k and k not in ids and all(8<=q<=1024 and not q&(q-1)for q in (w,h)) and
                    sz==w*h and fmt in (0xb,0x19),"invalid/duplicate texture descriptor")
            ids.add(k);pix=get(sz);total+=page(sz)
            require(crc32(pix)==cs,"texture payload CRC")
            ts.append(Texture(k,w,h,fmt,pix))
        require(total<=CAP and all(DRAW_ID.unpack_from(draws,i*DRAW_LEN)[0] in ids for i in range(nd)),
                "outside mirror cap or missing draw mapping")
        rgba=get(PIX*4);depth=get(PIX*4)
        require(crc32(rgba)==cc and crc32(depth)==zc,"reference plane corruption")
        frames.append(Frame(hdr,draws,pals,ts,rgba,depth))
    require(off==len(blob),"unexpected trailing capsule data")
    return tag,frames

def read(p):
    require(not p.is_symlink()and p.is_file()and p.stat().st_size<=MAX_BYTES,"not a bounded private capsule")
    return p.read_bytes()

def verify(blobs):
    # A full byte bijection, not a CRC/SHA-only trust shortcut.
    catalog={};keys=defaultdict(list);tag=None;prior={};worst=0;roles={}
    for role,blob in zip(ROLES,blobs,strict=True):
        t,frames=parse(blob,role,BUNDLE)
        if tag is None:tag=t
        require(tag==t,"different proof-bundle tags")
        summaries=[]
        for f in frames:
            current={}
            for x in f.textures:
                key=x.key()
                if x.handle in catalog:
                    old=catalog[x.handle]
                    require(key==old.key() and x.pixels==old.pixels,"cross-frame or cross-role live-ID alias")
                else:
                    require(not any(pix.pixels==x.pixels for pix in keys[key]),"duplicate canonical ID for exact immutable texture")
                    require(len(catalog)<256,"proof identity budget")
                    catalog[x.handle]=x;keys[key].append(x)
                current[x.handle]=page(len(x.pixels))
            overlap=sum((prior|current).values())
            require(overlap<=CAP,"two adjacent texture lease sets exceed private cap")
            reuse=sum(current[k]for k in current.keys()&prior.keys())
            summaries.append((f.header[0],reuse,sum(current.values())-reuse,overlap))
            worst=max(worst,overlap);prior=current
        roles[role]=summaries
    return dict(global_identities=len(catalog),two_pinned_peak_bytes=worst,roles=roles)

def canonical(blobs):
    h=sha256(b"private-proof-bundle-v2\0")
    for blob in blobs:
        h.update(struct.pack("<Q",len(blob)));h.update(blob)
    tag=h.digest()[:TAG];keys=defaultdict(list);next_id=0;stored=0
    encoded=[]
    for role,blob in zip(ROLES,blobs,strict=True):
        _,frames=parse(blob,role,LOCAL)
        for f in frames:
            local={};net={}
            for x in f.textures:
                key=x.key()
                found=next((y for y in keys[key]if y.pixels==x.pixels),None)
                if found is None:
                    next_id+=1;stored+=len(x.pixels)
                    require(next_id<=256 and stored<=32<<20,"proof key/byte budget")
                    found=Texture(next_id,x.w,x.h,x.fmt,x.pixels);keys[key].append(found)
                local[x.handle]=found.handle;net[found.handle]=found
            # Only texture identities are rewritten; original painter order,
            # per-draw palettes, UV/depth, and reference planes are untouched.
            d=bytearray(f.draws)
            for at in range(0,len(d),DRAW_LEN):
                DRAW_ID.pack_into(d,at,local[DRAW_ID.unpack_from(d,at)[0]])
            f.draws=bytes(d);f.textures=list(net.values());f.header=f.header[:3]+(len(net),)+f.header[4:]
        encoded.append(HEADER.pack(MAGIC,BUNDLE,N,role)+tag+b"".join(f.encode()for f in frames))
    return encoded,verify(encoded)

def main():
    import json
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("combat",type=Path);p.add_argument("scroll",type=Path)
    p.add_argument("--out",type=Path);a=p.parse_args()
    b=[read(a.combat),read(a.scroll)]
    if a.out:
        o=a.out.parent.resolve(strict=True)/a.out.name
        require(not o.exists()and not o.is_symlink(),"fresh private output directory required")
        generated,result=canonical(b)
        o.mkdir(mode=0o700)
        for role,blob in zip(ROLES,generated,strict=True):
            with (o/f"PROOF{role}.PRG").open("xb")as f:f.write(blob)
    else:result=verify(b)
    print(json.dumps(result,indent=2,sort_keys=True))
if __name__=="__main__":main()
