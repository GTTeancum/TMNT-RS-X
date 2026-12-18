"""Build a private 32-page sprite MVF1 and MVE1 Bug visual descriptor.

Do not commit or publish any outputs. Run next to recover_combat.py/recover_idle.py.
Usage: python3 -B pack_bug_visual.py OWNED.7z BASE_MARVEL_DIR NEW_MARVEL_DIR
       python3 -B pack_bug_visual.py OWNED.7z BASE_MARVEL_DIR --verify-only
"""
import argparse
from hashlib import sha256
import math
import os
from pathlib import Path
import stat
import struct
import subprocess
import sys

from recover_combat import get_many, read_anim
from recover_idle import ASSETS, read_zxnb_entries, crop_rgba

CLIPS = ("Fall", "Land", "Attack1")
COUNTS = (2, 3, 6)
ACTOR = b"/Animations/Enemies/Bug/BugRank01.zpbn"
BASE_N, TOTAL_N, MAX_SIDE = 27, 32, 160
MVE_HEAD = struct.Struct("<4s4H")
MVE_ROW = struct.Struct("<6H2hf")
MVF_HEAD = struct.Struct("<4s2H")
MVF_ROW = struct.Struct("<2H2h")
ASSET_ORDER = ("frames.mvf","encounter.mvc","walk.mvw","walk_anim.mva","ground.mvg")
PAIRS = ((0, 2, False), (1, 4, True), (3, 9, False), (5, 6, True), (7, 8, False))


def check(ok, why):
    if not ok:
        raise ValueError(why)


def read_bounded(path, cap):
    fd = os.open(path, os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "rb") as f:
        meta = os.fstat(f.fileno())
        check(stat.S_ISREG(meta.st_mode) and 0 < meta.st_size <= cap, f"invalid input: {path.name}")
        buf = f.read(cap+1)
        check(len(buf) == meta.st_size, f"size changed: {path.name}")
        return buf


def parse_mvf(buf, n):
    check(len(buf) >= MVF_HEAD.size and MVF_HEAD.unpack_from(buf) == (b"MVF1", n, 0),
          "invalid MVF1 header/count")
    pos = MVF_HEAD.size
    pages = []
    for _ in range(n):
        check(pos + MVF_ROW.size <= len(buf), "truncated MVF1 page header")
        w, h, x, y = MVF_ROW.unpack_from(buf, pos)
        pos += MVF_ROW.size
        check(1 <= w <= MAX_SIDE and 1 <= h <= MAX_SIDE, "invalid MVF1 page dimensions")
        end = pos + w*h*4
        check(end <= len(buf), "truncated MVF1 pixels")
        pixels = buf[pos:end]
        check(set(pixels[3::4]) <= {0, 255}, "invalid MVF1 alpha")
        pages.append((w,h,x,y,pixels))
        pos = end
    check(pos == len(buf), "trailing MVF1 data")
    return pages


def parse_mve(buf, pages):
    check(len(pages) == TOTAL_N and len(buf) == MVE_HEAD.size + sum(COUNTS)*MVE_ROW.size,
          "MVE1 exact length/page count required")
    check(MVE_HEAD.unpack_from(buf) == (b"MVE1", *COUNTS, 0), "invalid MVE1 header/count")
    rows = list(MVE_ROW.iter_unpack(buf[MVE_HEAD.size:]))
    seen = {}
    for index, row in enumerate(rows):
        page, sx, sy, w, h, reserved, x, y, dt = row
        check(BASE_N <= page < TOTAL_N and reserved == 0, "invalid MVE1 page/reserved")
        pw,ph,px,py,pixels = pages[page]
        check(px == 0 and py == 0, "unexpected packed page pivot")
        check(0 <= sx < pw and 0 <= sy < ph and 1 <= w <= pw-sx and 1 <= h <= ph-sy,
              "invalid MVE1 slice rectangle")
        check(math.isfinite(dt) and 0 < dt <= 4, "invalid MVE1 duration")
        previous = seen.setdefault(page, [])
        for j, ax, ay, aw, ah in previous:
            intersects = sx < ax+aw and ax < sx+w and sy < ay+ah and ay < sy+h
            # Attack frame 3 and 4 are authored as one visual, but their
            # durations are deliberately distinct. No other alias is legal.
            check(not intersects or ((j,index)==(8,9) and row[:8]==rows[j][:8]),
                  "invalid overlapping MVE1 slice")
        previous.append((index,sx,sy,w,h))
    check(set(seen)==set(range(BASE_N,TOTAL_N)) and rows[8][:8]==rows[9][:8],
          "missing packed page or authored Attack1 visual alias")
    return rows


def validate_base(files):
    frames, mvc, mvw, mva, mvg = (files[k] for k in ASSET_ORDER)
    pages = parse_mvf(frames, BASE_N)
    check(len(mvc)==180 and struct.unpack_from("<4s2H",mvc)==(b"MVC1",5,1),
          "expected matching five-frame MVC1 with walk visuals")
    check(len(mvw)==40 and struct.unpack_from("<4s2H",mvw)==(b"MVW1",1,0), "invalid MVW1")
    check(len(mva)==84 and struct.unpack_from("<4s4H",mva)==(b"MVA1",1,8,1,8),
          "expected 18 original hero walk pages")
    check(all(0 < dt[0] <= 4 for dt in struct.iter_unpack("<f",mva[12:])),
          "invalid MVA1 duration")
    check(len(mvg)==8+480*270*4 and struct.unpack_from("<4s2H",mvg)==(b"MVG1",480,270)
          and set(mvg[11::4])=={255}, "invalid opaque MVG1")
    return pages


def sprites(archive):
    atlas=ASSETS["bug"][0]
    anim,meta=read_anim(get_many(archive,[ACTOR])[ACTOR])
    check(meta==(1,["Default"],"",["BugTextureRank01"]), "unexpected Bug atlas layout")
    check(tuple(len(anim[n]["frames"]) for n in CLIPS)==COUNTS, "unexpected Bug clip counts")
    texture=read_zxnb_entries(archive,{atlas})[atlas]
    unique, logical = [], []
    for name in CLIPS:
        for f in anim[name]["frames"]:
            sx,sy,w,h=f["atlas_rect"]
            w,h,pixels=crop_rgba(texture,(sx,sy,w,h),None,0)
            fx,fy=f["draw_offset"]
            x,y=int(fx),int(fy)
            dt=f["duration_s"]
            check(f["texture_id"]==0 and (x,y)==(fx,fy) and -32768<=x<=32767 and -32768<=y<=32767
                  and 1<=w<=MAX_SIDE and 1<=h<=MAX_SIDE and set(pixels[3::4])=={0,255},
                  "unexpected Bug crop/pivot/alpha")
            check(math.isfinite(dt) and 0 < dt <= 4, "unexpected authored timing")
            signature=(w,h,x,y,pixels)
            if signature not in unique:
                unique.append(signature)
            logical.append((unique.index(signature),dt))
    check(len(unique)==10 and logical[8][0]==logical[9][0], "unexpected Bug frame duplication")
    return unique,logical


def pack_bug(archive, existing):
    unique,logical=sprites(archive)
    placements={}
    output=bytearray(MVF_HEAD.pack(b"MVF1",TOTAL_N,0)+existing[MVF_HEAD.size:])
    for page,(a,b,horizontal) in enumerate(PAIRS,BASE_N):
        aw,ah,*_=unique[a]; bw,bh,*_=unique[b]
        dw,dh=(aw+bw,max(ah,bh)) if horizontal else (max(aw,bw),ah+bh)
        check(1<=dw<=MAX_SIDE and 1<=dh<=MAX_SIDE, "Bug pair overflows MVF1 page")
        rgba=bytearray(dw*dh*4)
        for slot,sx,sy in ((a,0,0),(b,aw,0) if horizontal else (b,0,ah)):
            w,h,x,y,source=unique[slot]
            for row in range(h):
                p=4*((sy+row)*dw+sx)
                rgba[p:p+4*w]=source[4*row*w:4*(row+1)*w]
            placements[slot]=(page,sx,sy,w,h,0,x,y)
        output.extend(MVF_ROW.pack(dw,dh,0,0)+rgba)
    mve=MVE_HEAD.pack(b"MVE1",*COUNTS,0)+b"".join(
        MVE_ROW.pack(*placements[slot],dt) for slot,dt in logical)
    return bytes(output),mve,unique,logical


def verify(existing, packed, mve, unique, logical):
    check(packed[MVF_HEAD.size:len(existing)]==existing[MVF_HEAD.size:],
          "original MVF1 records changed")
    pages=parse_mvf(packed,TOTAL_N)
    rows=parse_mve(mve,pages)
    for row,(slot,time) in zip(rows,logical):
        page,sx,sy,w,h,_,x,y,dt=row
        ps,_,_,_,pixels=pages[page]
        ow,oh,ox,oy,source=unique[slot]
        check((w,h,x,y,dt)==(ow,oh,ox,oy,time), "round-trip metadata mismatch")
        for j in range(h):
            pos=4*((sy+j)*ps+sx)
            got=pixels[pos:pos+w*4]
            check(got==source[4*j*w:4*(j+1)*w], "round-trip pixel mismatch")
            # Mirror display uses source reversal inside the crop and
            # actor-relative origin -x-w, independent of packed page width.
            for i in range(w):
                src=w-1-i
                check(-x-w+i==-1-(x+src) and got[4*src:4*src+4]==source[4*(j*w+src):4*(j*w+src)+4],
                      "round-trip mirrored pixel mismatch")

    def expect_bad(desc, part, reader):
        try:
            reader(part)
        except ValueError:
            return
        raise AssertionError("accepted invalid "+desc)

    mve_reader=lambda part: parse_mve(part,pages)
    for label,offset,fmt,val in (
        ("pre-Bug page",12,"H",26), ("one-past page",12,"H",32),
        ("zero width",18,"H",0), ("edge sx",14,"H",pages[27][0]),
        ("huge width",18,"H",65535), ("huge height",20,"H",65535),
        ("outside right after valid start",14,"H",pages[27][0]-1),
        ("nonzero row reserved",22,"H",1), ("wrong clip count",4,"H",3),
        ("nonzero header reserved",10,"H",1), ("NaN duration",28,"I",0x7fc00000),
        ("zero duration",28,"f",0), ("overlap with Fall",12+2*20+4,"H",0),
        ("broken dedup pivot",12+9*20+12,"h",-34),
    ):
        bad=bytearray(mve)
        struct.pack_into("<"+fmt,bad,offset,val)
        expect_bad(label,bad,mve_reader)
    expect_bad("truncated MVE1",mve[:-1],mve_reader)
    expect_bad("trailing MVE1",mve+b"\0",mve_reader)
    expect_bad("truncated MVF1",packed[:-1],lambda b:parse_mvf(b,TOTAL_N))
    expect_bad("trailing MVF1",packed+b"\0",lambda b:parse_mvf(b,TOTAL_N))
    return len(rows)


def write_new_stage(target, files):
    parent=target.parent.resolve(strict=True)
    # A managed scratch mount may contain an empty .git marker without a
    # repository. Check for actual Git metadata, including linked worktrees.
    probe=subprocess.run(["git","-C",str(parent),"rev-parse","--git-dir"],
                         stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,check=False,
                         env={**{k:v for k,v in os.environ.items() if not k.startswith("GIT_")},"LC_ALL":"C"})
    check(probe.returncode!=0 and b"not a git repository" in probe.stderr,
          "refusing stage inside Git worktree or unverifiable directory")
    target=parent/target.name
    check(not target.exists() and not target.is_symlink(), "output path must be new")
    os.mkdir(target,0o700)
    written=[]
    try:
        for name,buf in files.items():
            fd=os.open(target/name,os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600)
            written.append(target/name)
            with os.fdopen(fd,"wb") as f:
                f.write(buf)
        for name,buf in files.items():
            check(read_bounded(target/name,len(buf))==buf,"stage readback mismatch")
    except BaseException:
        for path in written:
            path.unlink(missing_ok=True)
        target.rmdir()
        raise


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive",type=Path)
    p.add_argument("base",type=Path)
    p.add_argument("output",type=Path,nargs="?")
    p.add_argument("--verify-only",action="store_true")
    a=p.parse_args()
    if a.verify_only == (a.output is not None):
        p.error("pass either NEW_MARVEL_DIR or --verify-only")
    try:
        limits=(MVF_HEAD.size+BASE_N*(MVF_ROW.size+MAX_SIDE*MAX_SIDE*4),180,40,84,8+480*270*4)
        files={k:read_bounded(a.base/k,cap) for k,cap in zip(ASSET_ORDER,limits)}
        validate_base(files)
        old=files["frames.mvf"]
        packed,mve,unique,logical=pack_bug(a.archive,old)
        count=verify(old,packed,mve,unique,logical)
        files["frames.mvf"]=packed
        files["enemy_anim.mve"]=mve
        if a.output is not None:
            write_new_stage(a.output,files)
        print(f"PASS: {count} logical Bug frames, {len(unique)} unique sprites, "
              f"{TOTAL_N} MVF1 pages, {len(mve)} MVE1 bytes, 18 malformed-input rejects")
        for name in ("frames.mvf","enemy_anim.mve"):
            print(f"{name}: {len(files[name])} bytes, SHA-256 {sha256(files[name]).hexdigest()}")
        return 0
    except (OSError,ValueError,EOFError,struct.error) as exc:
        print(f"FAIL: {exc}",file=sys.stderr)
        return 1

if __name__=="__main__":
    sys.exit(main())
