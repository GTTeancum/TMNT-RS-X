#!/usr/bin/env python3
"""Opt-in observational sidecar for the existing independently closed window.
No launch, input, drawing, benchmark, or translation between clock domains.
SPDX-License-Identifier: GPL-3.0-or-later
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import struct

from commit_join import joined, page
from charge import check, integer, seal, Guard

MAX_GUEST=512
MAX_HOST=2048
HEAD=struct.Struct("<8sIIQQQIIIIQ")
ROW=struct.Struct("<10Q8I")
DEVICE=struct.Struct("<8sII")
NODE=struct.Struct("<QII")
GPU,CPU,PROOF,DISCARDED=1,2,4,8
I,PACK,PUT,OUT,POLL,READY,FLIP,DONE=range(8)
U32=(1<<32)-1
TMAX=1<<64
PHYS=64<<20
WARM_FLOOR=8<<20
PROBE_MEMORY_HOLDBACK=80<<10

def read_guest(blob):
    check(type(blob)is bytes and HEAD.size<=len(blob)<=HEAD.size+MAX_GUEST*ROW.size,'guest sidecar extent')
    tag,n,size,hz,present,qpc,owner,edge,old_ticket,arm,end=HEAD.unpack_from(blob)
    check(tag==b'TMNPHAS1' and size==ROW.size and 2<=n<=MAX_GUEST and len(blob)==HEAD.size+n*size
          and 0<present<end<TMAX and end-present==n and qpc>0 and old_ticket and arm,'guest sidecar header/close')
    integer(hz,1000,10**11);page(owner)
    first=dict(present=present,commit=qpc,owner=owner,edge=edge,ticket=old_ticket,arm=arm)
    rows=[]
    for i,row in enumerate(ROW.iter_unpack(blob[HEAD.size:])):
        *q,p,c,a,e,t,b,o,u,f,af=row
        check(c>qpc and p==present+1 and a!=owner and 0<((e-edge)&U32)<1<<31,'nonconsecutive guest phase/owner')
        page(a)
        check(f<16 and f&(GPU|CPU) in (GPU,CPU),'phase renderer path')
        gpu=bool(f&GPU);proof=bool(f&PROOF)
        check((not proof and not af) or (gpu and proof and af>arm and i==n-1),'phase anchor/arm mismatch')
        if t:
            check(t==old_ticket+1 and q[I] and q[OUT] and b in (0,t) and bool(o)==bool(u)
                  and bool(o)==bool(q[PUT]) and (not b or (o and q[READY]))
                  and (not q[READY] or o) and (not (q[FLIP] or q[DONE]) or b),'phase ticket/marker')
            old_ticket=t
        else:
            check(not b and not o and not u and not any(q),'unexpected ticket clocks on CPU-only row')
        if o:check(o%4096==0 and 4096<=o<PHYS and u%4==0 and 0<u<PHYS,'phase marker/PUT address')
        check((gpu and t and t==b and not f&DISCARDED and all(q)) or
              (not gpu and (not t or f&DISCARDED)), 'false GPU-ready or CPU fallback credit')
        packed=[qpc,*[x for x in q if x],c]
        check(all(a<=b for a,b in zip(packed,packed[1:])),'backwards or overlapping guest clocks')
        rows.append(dict(q=q,present=p,commit=c,owner=a,edge=e,ticket=t,ready=b,marker=o,put=u,flags=f,arm=af))
        owner,edge,present,qpc=a,e,p,c
    check(rows[-1]['flags']&(PROOF|GPU)==(PROOF|GPU),'missing held proof end frame')
    return hz,first,rows

def _read_host(blob,magic):
    check(type(blob)is bytes and DEVICE.size<=len(blob)<=DEVICE.size+2*MAX_HOST*NODE.size,'device sidecar extent')
    tag,np,nm=DEVICE.unpack_from(blob)
    check(tag==magic and np<=MAX_HOST and nm<=MAX_HOST
          and len(blob)==DEVICE.size+(np+nm)*NODE.size,'device sidecar header/close')
    rows=list(NODE.iter_unpack(blob[DEVICE.size:]))
    cuts=rows[:np],rows[np:]
    for c in cuts:
        check(all(r[0]for r in c) and all(a[0]<=b[0]for a,b in zip(c,c[1:])),'host phase time went backwards')
    return cuts

def read_device(blob):
    cuts=_read_host(blob,b'TMNDEV1\0')
    for _,chan,put in cuts[0]:
        check(chan<32 and put<=U32,'host DMA PUT shape')
    return cuts

def match_display(ext,blob):
    """Compare the original observer input with the independently recorded
    CRTC event stream and the actual selected-generation swap stream."""
    req,sw=_read_host(blob,b'TMNDSP1\0')
    a,b=ext['first'],ext['last'];lo,hi=a['host_ns'],b['host_ns']
    decoded_requests=[]
    for i,(t,e,owner) in enumerate(req,1):
        check(i==e,'omitted physical display request generation')
        if lo<t<hi:decoded_requests.append(dict(epoch=e,host_ns=t,owner=page(owner)))
    check(decoded_requests==ext['requests'],'display request tape does not match the observer')
    decoded_swaps=[];first=[];last=[]
    for j,(t,key,owner) in enumerate(sw,1):
        source=key>>30;epoch=key&((1<<30)-1)
        check(source<=2 and ((not source and not owner and not epoch) or (source and 0<epoch<=len(req))),
              'unrecognized or fabricated selected backing metadata')
        s=None
        if source:
            qt,qe,p=req[epoch-1]
            check(qe==epoch and qt<t and p==page(owner),'selected generation/source is not a device request')
            s=dict(sequence=j,host_ns=t,source='gl-selected' if source==1 else 'vga-shared',epoch=epoch,owner=owner)
        if lo<t<hi:
            decoded_swaps.append(s or dict(sequence=j,host_ns=t,source='unknown',epoch=None,owner=None))
        for bound,items in ((a,first),(b,last)):
            if t<=bound['host_ns']:items.append(s)
    check(decoded_swaps==ext['swaps'],'selected display tape does not match the observer')
    for anchor,window in ((a,first),(b,last)):
        at=[e for t,e,o in req if t<=anchor['host_ns']]
        check(bool(at) and at[-1]==anchor['epoch'] and len(window)>=2 and
              all(x and (x['epoch'],x['owner'])==(anchor['epoch'],anchor['owner']) for x in window[-2:]) and
              window[-1]['source']==window[-2]['source'],'held anchor lacks two consecutive matching selected swaps')
    return True

def phases(capture,plan,guest,device=None,display=None):
    """Retain the verifier's whole-window denominator; supplement, never replace."""
    original=joined(capture,plan)
    hz,first,rows=read_guest(guest)
    n=capture['native'];ext=capture['external']
    check(hz==n['clock_hz'] and len(rows)==len(n['frames']) and
          (first['present'],first['commit'],first['owner'])==
          (n['begin']['present'],n['begin']['commit'],n['begin']['base_owner']) and
          (rows[-1]['present'],rows[-1]['commit'],rows[-1]['owner'])==
          (n['end']['present'],n['end']['commit'],n['end']['base_owner']),
          'guest sidecar is not from this anchored native window')
    if display is not None:match_display(ext,display)
    host_a,host_b=ext['first']['host_ns'],ext['last']['host_ns']
    put_by=defaultdict(list);terminal=defaultdict(list)
    ambiguous=False
    offsets={x['marker']for x in rows if x['marker']}
    if device is not None:
        puts,ends=read_device(device)
        for t,ch,p in puts:
            if host_a<t<host_b:put_by[p].append((t,ch))
        for t,o,s in ends:
            if host_a<t<host_b and o in offsets:
                terminal[o,s].append(t)
        expected={(r['marker'],r['ticket'])for r in rows if r['marker']}
        # Unknown writes to the measurement's uncached marker or a renderer
        # restart undermine host attribution, not the normal app denominator.
        ambiguous=len(offsets)!=1 or bool(set(terminal)-expected)
    requests=ext['requests']; sw={}
    for s in ext['swaps']:
        if s['source'] in ('gl-selected','vga-shared') and s['epoch']!=ext['first']['epoch']:
            sw.setdefault(s['epoch'],s)
    report=[]
    prior_context='arming'
    counts=Counter()
    for i,(old,g) in enumerate(zip(n['frames'],rows)):
        good=old['discipline']==['normal']
        normal=good and prior_context=='normal'
        prior_context='normal' if good else 'excluded'
        r=old['request']
        check((g['present'],g['commit'])==(old['present'],old['commit'])
              and r is not None and r[1]==g['owner'],'phase row is not this committed owner')
        path=old['path'];is_gpu=bool(g['flags']&GPU)
        check(path in ('gpu','cpu','cpu-fallback') and is_gpu==(path=='gpu'),'not the 1P exact whole-frame path')
        if g['flags']&PROOF:check('parity-readback'in old['discipline'],'untimed proof within charged interval')
        if g['flags']&DISCARDED:check(path=='cpu-fallback','unreported discarded attempt')
        request=requests[r[0]-1]
        epoch=request['epoch'];shown=sw.get(epoch)
        host_prev=requests[r[0]-2]['host_ns'] if r[0]>1 else host_a
        rec=dict(present=g['present'],ticket=g['ticket'],owner=g['owner'],owner_irq=g['edge'],
                 independent_request_epoch=epoch,context='normal' if normal else 'excluded',
                 path=path,guest_brackets_qpc=None,device_phases_ns=None,selection=None,
                 exact_ownership_join=False,unknown=[])
        free=old['sample_free_bytes']
        if not is_gpu or old['upload_bytes'] or g['flags']&PROOF:
            rec['memory_comparability']='incomparable-fallback-upload-or-proof'
        elif free<=WARM_FLOOR+PROBE_MEMORY_HOLDBACK:
            rec['memory_comparability']='incomparable-missing-or-near-sampled-floor'
        else:
            rec['memory_comparability']='warm-above-sampled-floor-only'
        rec['sample_free_bytes']=free
        if shown:
            rec['selection']=dict(source=shown['source'],host_request_to_swap_ns=shown['host_ns']-request['host_ns'],
                                  swap_ordinal=shown['sequence'])
        elif is_gpu:rec['unknown'].append('not-independently-shown')
        if g['ticket']:
            q=g['q']
            # Observed ready is a guest upper bound, not a stopwatch inside NV2A.
            rec['guest_brackets_qpc']={
                'pack_including_publication_until_observed':q[PUT]-q[PACK] if q[PUT] and q[PACK] else None,
                'submit_including_pack':q[OUT]-q[I],
                'put_observed_to_ready_observed':q[READY]-q[PUT] if q[PUT] and q[READY] else None,
                'poll_start_to_ready_observed':q[READY]-q[POLL] if q[POLL] and q[READY] else None,
                'confirmed_ready_to_committed_owner':g['commit']-q[READY] if q[READY] else None,
                'hal_flip_call':q[DONE]-q[FLIP] if q[DONE] and q[FLIP] else None,
            }
            why=None
            marker_at=terminal.get((g['marker'],g['ticket']),[])
            if device is None:why='no-device-sidecar'
            elif display is None:why='no-display-sidecar'
            elif ambiguous:why='unclosed-device-marker-stream'
            elif not g['marker']:why='unpublished-or-unattributed-attempt'
            elif len(marker_at)!=1:why='missing-or-repeated-exact-terminal'
            elif not host_prev<marker_at[0]<request['host_ns']:why='terminal-outside-owner-window'
            else:
                at=marker_at[0]
                matches=[(time,ch)for time,ch in put_by[g['put']] if host_prev<time<at]
                if len(matches)!=1 or matches[0][1]!=0:why='missing-or-repeated-exact-put'
                else:
                    start,chan=matches[0]
                    # The exact address and monotonic window must both match.
                    # These are xemu device dispatch timestamps, not GL GPU timer queries.
                    rec['device_phases_ns']={'channel':chan,'put_to_terminal_dispatch':at-start,
                                             'terminal_dispatch_to_request':request['host_ns']-at}
            if why:rec['unknown'].append(why)
        if is_gpu:
            rec['exact_ownership_join']=device is not None and display is not None and not rec['unknown']
            # A held proof includes compare/export/sleep and may never be used as normal performance.
            counts['gpu_ordinary' if normal else 'gpu_excluded']+=1
            if rec['exact_ownership_join']:counts['joined_ordinary' if normal else 'joined_excluded']+=1
            else:counts['unknown_ordinary' if normal else 'unknown_excluded']+=1
        elif path=='cpu-fallback':counts['fallback_retained']+=1
        else:counts['cpu_retained']+=1
        report.append(rec)
    return dict(original_window=original,same_run_phase_diagnostics=report,path_counts=dict(counts),
                memory_holdback_bytes=PROBE_MEMORY_HOLDBACK,memory_comparability_never_proves_peak_or_no_probe_effect=True,
                cross_checked_display_sidecar=display is not None,
                guest_qpc_hz=hz,host_clock='independently-verified-monotonic-only',cross_clock_mapping=None,
                device_dispatch_is_gl_completion=False,timing_claim=False,stock_performance=None)

def load_checked(path,expected,n):
    check(path.is_file() and path.stat().st_size<=n,'sidecar missing or unbounded')
    b=path.read_bytes()
    check(len(b)<=n and hashlib.sha256(b).hexdigest()==seal(expected),'private sidecar hash differs')
    return b

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('capture','plan','guest','device','display'):
        p.add_argument('--'+k,type=Path,required=k in ('capture','plan','guest'))
        p.add_argument('--'+k+'-sha',required=k in ('capture','plan','guest'))
    p.add_argument('--same-monotonic-verified',action='store_true')
    a=p.parse_args()
    try:
        read=lambda k,n: load_checked(getattr(a,k),getattr(a,k+'_sha'),n)
        c=json.loads(read('capture',32<<20));pl=json.loads(read('plan',16384))
        check(c['binding']['preregistered_plan']==a.plan_sha,'plan binding differs')
        check(bool(a.device)==bool(a.device_sha)==bool(a.display)==bool(a.display_sha),
              'both device and display sidecars with hashes, or neither, are required')
        check(not a.device or a.same_monotonic_verified,
              'device and display event clock provenance must be established together')
        out=phases(c,pl,read('guest',HEAD.size+MAX_GUEST*ROW.size),
                   read('device',DEVICE.size+2*MAX_HOST*NODE.size) if a.device else None,
                   read('display',DEVICE.size+2*MAX_HOST*NODE.size) if a.display else None)
        print(json.dumps(out,sort_keys=True,indent=2))
    except (Guard,ValueError,KeyError,TypeError,IndexError,OSError,struct.error) as e:
        p.exit(2,'inconclusive: '+str(e)+'\n')

if __name__=='__main__':
    main()
