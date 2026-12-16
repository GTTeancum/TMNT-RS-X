#!/usr/bin/env python3
"""TCR2 structural planner only. Use the actual packed C oracle for parity."""
import argparse,json,math,struct,subprocess,tempfile
from pathlib import Path

W,H=400,240
LIMIT=32<<20
BPP=(32,24,16,16,16,16,16,8,8,8,4,4,4,8)
def native_float(x):return struct.unpack("<f",struct.pack("<f",x))[0]
def clipped(a,bound):
    return min(bound,max(0,math.ceil(native_float(a-.5))))
def box(draw):
    l,t,w,h,angle,cx,cy,z=struct.unpack_from("<8f",draw,68)
    if not all(map(math.isfinite,[l,t,w,h,angle,cx,cy,z])):raise ValueError("non-finite native coverage")
    if w<=0 or h<=0:return (0,0,0,0)
    if angle:return (0,0,W,H) # intentionally conservative, never evidence of exact span
    return clipped(l,W),clipped(t,H),clipped(native_float(l+w),W),clipped(native_float(t+h),H)

def parse(path):
    n=path.stat().st_size
    if path.is_symlink() or not 12<=n<=LIMIT:raise ValueError("bad extent")
    m=path.read_bytes();i=0
    def take(k):
        nonlocal i
        if k<0 or k>len(m)-i:raise ValueError("truncated stream")
        b=m[i:i+k];i+=k;return b
    def u(k=1):return struct.unpack("<"+"I"*k,take(k*4))
    h,ver,frame=u(3)
    if h!=0x31524354 or ver!=2:raise ValueError("not TCR2")
    tex=[];commands=[];ordered=[];seed=None;target=False;planes=False;verify=False;pn=W*H*4; rawplanes=None
    while i<len(m):
        k,=u()
        if k==6:
            d,t,r=u(3)
            if (d,t,r)!=(len(commands),len(tex),1)or i!=len(m)or not(planes and verify and target and seed and d):
                raise ValueError("unsealed capture")
            return frame,seed,ordered,rawplanes
        if verify:raise ValueError("draw after final raw witness")
        if k==4:
            tid,w,h,n,role=u(5)
            if target or (tid,w,h,role)!=(0,W,H,1)or n not in(0,1):raise ValueError("wrong logical target")
            target=True
            if n:seed=("raw",take(pn*2))
        elif k==1:
            tid,rgba=u(2)
            if not target or planes or tid:raise ValueError("wrong clear")
            # An exact whole logical clear replaces all preceding effects.
            seed=("full-clear",rgba);ordered=[]
        elif k==2:
            tid,w,h,f,n,filt=u(6)
            if planes or len(tex)>=384 or tid!=len(tex) or not all(8<=d<=1024 and d&(d-1)==0 for d in (w,h)) or f>=len(BPP) or n!=w*h*BPP[f]//8 or filt>3:raise ValueError("bad texture layout")
            mark,z=u(2)
            if mark!=7 or z and (z>=n or f!=7):raise ValueError("bad packed extent")
            data=take(z if z else n)
            if z and data[:4]!=b"TD01":raise ValueError("bad dictionary magic")
            # Identity is compared on real source bytes, not hashes or pointers.
            tex.append((w,h,f,filt,z,data))
        elif k==3:
            has,filt=u(2);d=take(104);state=take(412)
            tx,tr,fx,fy=struct.unpack_from("<4I",d)
            if not target or seed is None or planes or tr or fx>1 or fy>1 or has>1 or filt>3 or tx!=0xffffffff and tx>=len(tex) or has and tx==0xffffffff or struct.unpack_from("<I",state)[0]!=412:
                raise ValueError("bad original draw")
            pal=take(1024)if has else b""
            src=tex[tx]if tx!=0xffffffff else None
            commands.append(k)
            if len(commands)>8192:raise ValueError("too many draws")
            xy=box(d)
            if xy[0]<xy[2] and xy[1]<xy[3]:
                ordered.append(((d[4:],state,src,pal,filt),xy,len(commands)))
        elif k==8:
            tid,=u()
            if planes or not target or tid:raise ValueError("bad raw planes")
            planes=True
            rawplanes=take(pn*2)
        elif k==5:
            tid,cf,zf=u(3)
            if not planes or tid:raise ValueError("missing planes")
            verify=True
        else:raise ValueError("unknown operation")
    raise ValueError("missing native footer")

def tiles(frame,tw,th):
    n,seed,ds,_=frame
    cells=[]
    for y in range(0,H,th):
        for x in range(0,W,tw):
            box=(x,y,min(W,x+tw),min(H,y+th))
            lst=[]
            for desc,b,index in ds:
                c=(max(box[0],b[0]),max(box[1],b[1]),min(box[2],b[2]),min(box[3],b[3]))
                if c[0]<c[2] and c[1]<c[3]:lst.append((desc,c,index))
            cells.append((box,lst))
    return n,seed,cells

def estimates(L,R,tw,th):
    nf,os,A=tiles(L,tw,th);ng,ns,B=tiles(R,tw,th)
    if ng!=nf+1:raise ValueError("not consecutive original capture")
    equal=0;prefix_notes=[];dirty=0;fullcost=0;optimistic=0
    dirtyareas=[]
    for (b,seq1),(c,seq2) in zip(A,B,strict=True):
        if b!=c:raise ValueError("wrong tile configuration")
        total=lambda seq:sum((b[2]-b[0])*(b[3]-b[1]) for _,b,_ in seq)
        fullcost+=total(seq2)
        # A changed initial image is an unknown cross-tile dependency here:
        # never trust concordant draw lists to preserve the prior final.
        l=0
        if os==ns:
            for x,y in zip(seq1,seq2):
                if x[:2]!=y[:2]:break
                l+=1
        if os==ns and l==len(seq1)==len(seq2):equal+=1;continue
        dirty+=1;prefix_notes.append(l);optimistic+=total(seq2[l:])
        dirtyareas.extend((v[2]-v[0])*(v[3]-v[1]) for _,v,_ in seq2[l:])
    return dict(logical_tile=[tw,th],count=len(A),exact_lists_equal=equal,old_seed_equal=os==ns,
        dirty=dirty,all_bbox_per_draw_samples=fullcost,
        optimistic_suffix_bbox_samples_with_free_exact_checkpoint=optimistic,
        dirty_tiles_with_reusable_nonzero_prefix=sum(v>0 for v in prefix_notes),
        suffix_draw_fragments_at_geometry_threshold=sum(v>=2048 for v in dirtyareas),
        suffix_draw_fragments=len(dirtyareas),
        qualification="upper-bound geometry only; no pixel proof, source residency timing, or grouped-band measurements")
def verify_temporal(L,R,left,right,replay,tw,th):
    nf,os,A=tiles(L,tw,th);ng,ns,B=tiles(R,tw,th)
    if ng!=nf+1 or os[0]!="full-clear" or ns[0]!="full-clear":
        raise ValueError("expected adjacent real frames starting from whole clears")
    if replay.is_symlink() or not replay.is_file():raise ValueError("missing pinned host oracle")
    def run(*args):
        return subprocess.run([replay,*args],check=True,text=True,capture_output=True).stdout
    # Both positive full-frame validations are independent of the retained plan.
    for p in (left,right):
        run(p,"1")
    combined=[]
    with tempfile.TemporaryDirectory(prefix="tmnx-private-checkpoint-")as tmp:
        p=Path(tmp)/"prefix.bin"
        for (b,seq1),(c,seq2) in zip(A,B,strict=True):
            if b!=c:raise ValueError("wrong grid")
            pref=0
            if os==ns:
                for x,y in zip(seq1,seq2):
                    if x[:2]!=y[:2]:break
                    pref+=1
            if os==ns and pref==len(seq1)==len(seq2):
                for plane in (0,W*H*4):
                    for y in range(b[1],b[3]):
                        start=plane+(y*W+b[0])*4;end=start+(b[2]-b[0])*4
                        if L[3][start:end]!=R[3][start:end]:
                            raise ValueError("compare-equal command lists changed native raw pixels")
                combined.append("unchanged");continue
            dims=tuple(str(z)for z in(b[0],b[1],b[2]-b[0],b[3]-b[1]))
            # Common prefix can occur at different global ordinals. A tile
            # sees only its exact ordered contributors, never unrelated draws.
            if pref:
                previous,current=seq1[pref-1][2],seq2[pref-1][2]
                run("--prefix",left,p,*dims,str(previous))
                run("--suffix",right,p,*dims,str(current))
                combined.append("exact-suffix")
            else:
                run("--prefix",right,p,*dims,"0")
                run("--suffix",right,p,*dims,"0")
                combined.append("rebuilt")
            p.unlink()
    assert len(combined)==len(A)
    return dict(logical_tile=[tw,th],all_real_rgba_d24_pixels_compared=W*H,full_originals_checked=2,
          tiles={k:combined.count(k) for k in sorted(set(combined))},
          scope="Offline proof; each tile isolated. No performance, optical, or stock inference.")
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("a",type=Path);p.add_argument("b",type=Path)
    p.add_argument("--oracle",type=Path);p.add_argument("--shape",type=int,nargs=2,default=(25,15))
    a=p.parse_args();L,R=map(parse,(a.a,a.b))
    if a.oracle:
        if tuple(a.shape)not in((25,15),(16,16),(100,30),(400,30)):raise ValueError("unqualified grid")
        print(json.dumps(verify_temporal(L,R,a.a.resolve(),a.b.resolve(),a.oracle.resolve(),*a.shape),indent=2))
    else:print(json.dumps([estimates(L,R,*size) for size in ((25,15),(16,16),(100,30),(400,30))],indent=2))
if __name__=="__main__":main()
