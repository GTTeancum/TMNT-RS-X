#!/usr/bin/env python3
"""Archived physical RGB only; not a source draw, alpha, D24 or speed result."""
import argparse,hashlib,json
from pathlib import Path

W,H,OW,OH=400,240,640,480
HDR=b"P6\n640 480\n255\n"
SHAPES=((25,15),(16,16),(100,30),(400,30))
def mapping(v,w,n):return (2*v+1)*w//(2*n)
def recover(ppm):
    if not ppm.startswith(HDR)or len(ppm)!=len(HDR)+OW*OH*3:raise ValueError("physical format changed")
    a=memoryview(ppm)[len(HDR):]
    if any(a[:48*OW*3])or any(a[432*OW*3:]):raise ValueError("nonblack native letterbox")
    src=bytearray(W*H*3); flags=bytearray(W*H)
    for y in range(384):
        sy=mapping(y,H,384)
        for x in range(640):
            sx=mapping(x,W,640)
            j=sy*W+sx;i=((y+48)*640+x)*3
            rgb=a[i:i+3]
            if flags[j]and src[3*j:3*j+3]!=rgb:raise ValueError("native duplicates disagree with sample mapping")
            flags[j]=1;src[3*j:3*j+3]=rgb
    if not all(flags):raise ValueError("logical coordinates not fully visible")
    return bytes(src)
def view(src,rect):
    ox,oy,dw,dh=rect
    if min(ox,oy)<0 or min(dw,dh)<1 or ox+dw>OW or oy+dh>OH:raise ValueError("bad viewport")
    out=bytearray(OW*OH*3)
    for y in range(dh):
        sy=mapping(y,H,dh)
        for x in range(dw):
            sx=mapping(x,W,dw)
            a=((oy+y)*OW+ox+x)*3;b=(sy*W+sx)*3
            out[a:a+3]=src[b:b+3]
    return bytes(out)
def bins(n,srcsize,step):
    # Derive individual destination intervals from global source sampling,
    # never round tile width independently or sample from local tile origin.
    groups={}
    for x in range(n):
        b=mapping(x,srcsize,n)//step
        if b not in groups:groups[b]=[x,x+1]
        else:groups[b][1]=x+1
    return groups
class Page:
    """Test model: per-physical backing owns the exact previously written RGB."""
    def __init__(self):
        self.key=None;self.last={};self.rgb=bytearray(OW*OH*3)
    def draw(self,src,shape,rect,life,sample):
        tw,th=shape;ox,oy,dw,dh=rect;k=(shape,rect,life,sample)
        if self.key!=k:
            self.rgb[:]=bytes(OW*OH*3);self.last.clear();self.key=k
        xs,ys=bins(dw,W,tw),bins(dh,H,th)
        dirty=0;paint=0
        for ty,(t,b)in ys.items():
            for tx,(l,r)in xs.items():
                x0=tx*tw;x1=min(W,x0+tw);y0=ty*th;y1=min(H,y0+th)
                band=b"".join(src[3*(y*W+x0):3*(y*W+x1)]for y in range(y0,y1))
                if self.last.get((tx,ty))==band:continue
                self.last[tx,ty]=band;dirty+=1;paint+=(r-l)*(b-t)
                for y in range(t,b):
                    sy=mapping(y,H,dh)
                    for x in range(l,r):
                        a=((oy+y)*OW+ox+x)*3;c=(sy*W+mapping(x,W,dw))*3
                        self.rgb[a:a+3]=src[c:c+3]
        return dirty,paint
def check(frames):
    out=[];standard=(0,48,640,384); alternate=(13,65,611,351)
    for shape in SHAPES:
        a,b=Page(),Page();changes=[]
        for i,(page,idx,rect,life,sample)in enumerate([
            (a,0,standard,1,11),(b,1,standard,2,11),(a,0,standard,1,11),
            (b,0,standard,2,11),(a,1,alternate,1,12),(b,1,alternate,2,12),
            (a,1,alternate,3,12),(a,1,standard,3,13),(b,1,standard,2,13)]):
            src=frames[idx]
            changes.append(page.draw(src,shape,rect,life,sample))
            if bytes(page.rgb)!=view(src,rect):raise ValueError("partial scanout does not match global reference")
        if changes[2]!=(0,0)or not all(changes[i][0]>0 for i in (0,1,4,5,6,7,8)):
            raise ValueError("page lifecycle control unexpectedly passed by stale reuse")
        out.append(dict(tile=shape,scenario_receipts=changes))
    return out
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("gate67",type=Path);p.add_argument("gate71",type=Path);a=p.parse_args()
    held67="a13f2796b56460a21aca874e0f21ae48019cff71ec9c55de90707a4e7c07e3e2"
    held71="ab7a6942f7c3eee1ae864443b675b5dd386ad44ccd1daacf219aad5cd6d9a690"
    proof=[];frames=[];same=[]
    for f,h in zip((a.gate67,a.gate71),(held67,held71)):
        ppm=f.read_bytes()
        if hashlib.sha256(ppm).hexdigest()!=h:raise ValueError("wrong independently verified optical frame")
        src=recover(ppm)
        if view(src,(0,48,640,384))!=ppm[len(HDR):]:raise ValueError("visible sampling mismatch")
        frames.append(src);proof.append(h)
        # Independent optical corruption of a single duplicate must be rejected.
        c=bytearray(ppm);c[len(HDR)+(48*OW+1)*3]^=0x80
        try:recover(c)
        except ValueError:same.append(True)
        else:raise ValueError("corrupted duplicate survived")
    assert all(same)
    print(json.dumps(dict(independent_archival_ppm_verified=proof,exact_round_trip_logical_rgb_pixels=2*W*H,
        exact_round_trip_phys_rgb_pixels=2*OW*OH,optical_negative_controls=len(same),
        synthetic_page_transition_tests=check(frames),
        scope="isolated authentic Gate 67 and 71 optical pixels; synthetic alternation, origin and backing tests only. No source tile, RGBA/D24, cadence, operational speed, or 164 evidence."),indent=2))
if __name__=="__main__":main()
