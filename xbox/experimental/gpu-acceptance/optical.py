"""Host-only exact logical pixels plus independent 640x480 display readback.
Byte-equality model; it never attests that a producer actually owned a screen."""
from array import array
import hashlib,sys
from charge import check,integer
W,H=400,240
OW,OH=640,480
RGBA=W*H*4
PPM=b'P6\n640 480\n255\n'
HARD_CAP=64*1024*1024

def bytes_ok(v,n,name):
    check(type(v)is bytes and len(v)==n,'incorrect '+name+' dimensions')
    return v
def validate_d24(buf):
    raw=bytes_ok(buf,RGBA,'D24')
    a=array('I');a.frombytes(raw)
    if sys.byteorder!='little':a.byteswap()
    check(all(n<=0xffffff for n in a),'noncanonical 24-bit depth')
    return raw
def rgb_output(rgba):
    p=bytes_ok(rgba,RGBA,'RGBA')
    # Independent exact destination-center nearest rule, not output-owner
    # hash. Original 400x240 projected to 640x384, centered vertically.
    out=bytearray(OW*OH*3)
    for dy in range(384):
        sy=(2*dy+1)*H//(2*384)
        row=sy*W*4
        dst=(dy+48)*OW*3
        for dx in range(640):
            sx=(2*dx+1)*W//1280
            out[dst+3*dx:dst+3*dx+3]=p[row+4*sx:row+4*sx+3]
    return PPM+bytes(out)
def optical_equal(ref, trial, external_ref, external_trial):
    a,z=ref;b,q=trial
    check(bytes_ok(a,RGBA,'CPU RGBA')==bytes_ok(b,RGBA,'GPU RGBA'),'logical RGBA changed')
    check(validate_d24(z)==validate_d24(q),'logical D24 changed')
    target=rgb_output(a);size=len(target)
    check(bytes_ok(external_ref,size,'CPU PPM').startswith(PPM),'CPU PPM header changed')
    check(bytes_ok(external_trial,size,'GPU PPM').startswith(PPM),'GPU PPM header changed')
    check(external_ref==target and external_trial==target,'physical displayed pixels differ from exact CPU oracle')
    sha=lambda x:hashlib.sha256(x).hexdigest()
    return {'rgba':sha(a),'d24':sha(z),'full_visible_ppm':sha(target),
            'logical_words_compared_each_plane':W*H,'display_pixels_compared':OW*OH,
            'attested_independent_external_capture':False}
def memory_model(cap,seed,events):
    """Allocation high-water from a normalized complete ownership ledger.
    Unknown allocation families or sparse available-page snapshots cannot prove a peak."""
    check(integer(cap)==HARD_CAP,'not 64 MiB original-memory mode')
    floor=integer(seed,1,cap);live={};cur=floor;hi=floor
    for row in events:
        check(type(row)is tuple and len(row)==5,'unexpected event')
        op,ident,phase,owned,transient=row
        check(type(ident)is str and bool(ident)and type(phase)is str and bool(phase),'missing resource identity or lifecycle phase')
        n=integer(owned);t=integer(transient)
        if op=='reserve':
            check(ident not in live and n>0,'duplicate/empty reservation')
            # Transient decode/stage allocation may coexist with the new
            # backing and everything still held. Never charge less.
            peak=cur+n+t;check(peak<=cap,'64 MiB transient peak exceeded')
            hi=max(hi,peak);live[ident]=n;cur+=n
        elif op=='release':
            check(n==0 and t==0 and ident in live,'release of unowned allocation')
            cur-=live.pop(ident)
        else:raise ValueError('unknown allocation side effect (not covered)')
    check(not live,'missing resource retirement')
    return {'computed_peak_bytes':hi,'capacity_bytes':cap,'did_not_install_a_guest':True,
            'native_allocator_coverage_verified':False}
