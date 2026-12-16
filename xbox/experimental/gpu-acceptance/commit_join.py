#!/usr/bin/env python3
"""Join bounded installed-emulator scanout metadata to real application commits.
Not a launcher, workload replayer, pixel producer, or a stock FPS measurement.
SPDX-License-Identifier: GPL-3.0-or-later
"""
from collections import Counter, defaultdict
from pathlib import Path
import argparse
import hashlib
import json

from charge import check, integer, q, seal

CAP = 64 << 20
PIXEL_PAGE_BYTES = 640*480*4
MAX = 32768
FRAME_KEYS = {'present','tick','prev','commit','idle','discipline','request',
              'cohort','path','original_draws','gpu_only','mixed','cpu',
              'discarded','upload_bytes','copy_ticks','retire_ticks','sample_free_bytes'}
CONTEXTS = {'normal','title-load','stage-load','pause','operator-hold',
            'parity-readback','trace-flush','arming'}
PATHS = {'cpu-fallback','mixed','gpu','cpu'}
FREE_PHASES = {'before-title','menu','entry-load','entry-ready','room-transition',
               'busy','return','post-retire','teardown','observer'}
TAP_PATHS = {'gl-selected','vga-shared','unknown'}
SEAL_FIELDS = {'xbe','disc','game_objects','renderer_objects','audio_objects',
               'asset_manifest','emulator_binary','emulator_configuration',
               'meter_schema','normal_input_boundary_contract','preregistered_plan'}

def fields(x,wanted,why):
    check(type(x)is dict and set(x)==wanted,why)
    return x

def page(a):
    a=integer(a,4096,CAP-PIXEL_PAGE_BYTES)
    check(not a%4096,'unmapped scanout backing')
    return a

def ns(x,hz):
    return x*10**9//hz

def hist(values):
    if not values:return None
    return dict(n=len(values), **{f'{name}_ms':round(q(values,n,100)/10**6,6)
       for name,n in [('p50',50),('p95',95),('p99',99),('worst',100)]})

def group(c):
    check(type(c)is list and len(c)==6,'expected phase/stage/gate/wave/enemy/camera')
    ph,ep,g,w,visible,x=c
    check(ph in ('busy','scroll','room','menu'),'unidentified stage boundary')
    integer(ep,0,16);integer(g,-1,65535);integer(w,-1,65535)
    integer(visible,0,1000);integer(x,-65536,65536)
    if ph=='busy':check(ep>0 and g>=0 and visible>=2,'not native occupied combat')
    if ph in ('scroll','room'):check(ep>0,'no authored room')
    return tuple(c)

def stats(rows):
    return {attr:hist([z[attr]for z in rows])for attr in
            ('wall_ns','scheduled_idle_ns','charged_ns','charged_before_copy_ns',
             'copy_ns','retire_ns')}

def bounded_records(seq, minimum=0):
    check(type(seq)is list and minimum<=len(seq)<=MAX,'bounded capture or missing records')
    return seq

def cohort_report(rows, path_not_proven, minimum):
    p=Counter()
    for f in rows:
        p[f['path']+'_commits']+=1
        p['original_draws']+=f['original_draws'];p['gpu_only_draws']+=f['gpu_only']
        p['mixed_draws']+=f['mixed'];p['cpu_draws']+=f['cpu'];p['discarded_attempts']+=f['discarded']
        p['upload_frames']+=f['upload_bytes']!=0;p['upload_bytes']+=f['upload_bytes']
        p['known_visible_gpu_commits']+=f['same_epoch_gpu_swap']
        p['not_synchronized_gpu_commits']+=(f['path']in ('gpu','mixed') and not f['same_epoch_gpu_swap'])
        p['confirmed_new_cpu_scanouts']+=f['same_epoch_cpu_swap']
    return {'all_clean_native_commits':stats(rows),
            'independently_shown_gpu_commits':stats([f for f in rows if f['same_epoch_gpu_swap']]),
            'closed_cohort_count_at_least_minimum':len(rows)>=minimum,
            'path_counts':dict(p),'timing_only_without_complete_display_join':path_not_proven,
            'actual_hardware_fps':None}

def joined(raw, plan):
    """Normalizes complete bounded sample windows; never substitutes for physical proof."""
    fields(plan,{'schema','minimum_busy','maximum_ns','retained_window_neighbors','native_boundary'},
           'invalid preregistered plan')
    check(plan['schema']=='TMNX-active-plan-v1','wrong plan schema')
    min_busy=integer(plan['minimum_busy'],60,8192)
    max_ns=integer(plan['maximum_ns'],10**8,120*10**9)
    check(plan['retained_window_neighbors']==1 and plan['native_boundary']=='post-real-present-qpc',
          'movement is not a present; transition neighbor exclusion is mandatory')
    fields(raw,{'schema','binding','native','external','memory'},'wrong capture shape')
    check(raw['schema']=='TMNX-active-window-v1','wrong native application witness schema')
    b=fields(raw['binding'],SEAL_FIELDS,'missing game/data/audio/environment/plan provenance')
    for v in b.values():seal(v)
    native=fields(raw['native'],{'clock_hz','completed','dropped','buffered_only','begin','end','frames'},
                  'native cohort requires closed ordinals and preallocated buffers')
    check(native['completed'] is True and native['dropped']==0 and native['buffered_only'] is True,
          'trace overflow, unclosed measurement, or timed logging/readback')
    hz=integer(native['clock_hz'],1000,10**11)
    ext=fields(raw['external'],{'capture_kind','completed','dropped','first','last','requests','swaps'},
               'emulator trace shape')
    check(ext['capture_kind']=='display-metadata-only'and ext['completed'] is True and ext['dropped']==0,
          'external capture read pixels, overflowed, or failed to close')
    begin=fields(native['begin'],{'commit','present','base_owner','held_at_anchor'},'missing native begin')
    end=fields(native['end'],{'commit','present','base_owner','held_at_anchor'},'missing native end')
    check(begin['held_at_anchor'] is True and end['held_at_anchor'] is True,
          'no independent quiescent anchors; cannot align alternating pages')
    bef=fields(ext['first'],{'host_ns','epoch','owner','serial_barrier','stable_swaps'},
               'missing host begin anchor')
    aft=fields(ext['last'],{'host_ns','epoch','owner','serial_barrier','stable_swaps'},
               'missing host end anchor')
    host_a=integer(bef['host_ns'],1); host_b=integer(aft['host_ns'],host_a+1,host_a+max_ns)
    e0=integer(bef['epoch'],0); e1=integer(aft['epoch'],e0)
    check(all(y['serial_barrier']is True and integer(y['stable_swaps'])>=2 for y in (bef,aft)),
          'ambiguous clock boundary or held selection')
    check(page(begin['base_owner'])==page(bef['owner'])and page(end['base_owner'])==page(aft['owner']),
          'independent actual owner disagrees on a phase anchor')

    reqs={}
    last=host_a
    for idx,r in enumerate(bounded_records(ext['requests']), e0+1):
        fields(r,{'epoch','host_ns','owner'},'incomplete actual device write witness')
        t=integer(r['host_ns'],host_a+1,host_b-1)
        check(t>last and integer(r['epoch'])==idx,'lost/reordered actual CRTC requests')
        reqs[idx]=(t,page(r['owner']));last=t
    check(e1==e0+len(reqs),'filtered or incomplete physical request denominator')
    check((reqs[e1][1] if reqs else bef['owner'])==aft['owner'],
          'final observed owner changed outside registered writes')

    by_epoch={}
    swap_prior=0;ts=host_a;prior_epoch=e0
    for j,s in enumerate(bounded_records(ext['swaps'],1)):
        fields(s,{'sequence','host_ns','source','epoch','owner'},'missing actual composed/closed swap')
        now=integer(s['host_ns'],host_a+1,host_b-1)
        si=integer(s['sequence'],1)
        check((j==0 or si==swap_prior+1) and now>ts and s['source'] in TAP_PATHS,
              'missing/repeated/reordered compositor sample')
        swap_prior,ts=si,now
        if s['source']=='unknown':
            check(s['epoch'] is None and s['owner'] is None,'invented identity for unknown display')
            continue
        g=integer(s['epoch'],e0,e1); ph=page(s['owner'])
        if g==e0:
            check(ph==bef['owner'] and not by_epoch,'old anchor shown after newer observed swap')
            continue
        t,p=reqs[g]
        check(t<now and p==ph and g>=prior_epoch,'display tag from a stale, wrong or future transaction')
        # Same address on successive flips does not imply same displayed generation.
        prior_epoch=g
        if g in by_epoch:
            check(s['source']==by_epoch[g]['source'],'source changed within a tagged display epoch')
        else:by_epoch[g]=s

    last_present=integer(begin['present'],0);last_commit=integer(begin['commit'],1)
    frame_records=bounded_records(native['frames'],2)
    prior_tick=0; application_request=0
    ignored=Counter(); clean=[];groups=defaultdict(list)
    previous_discipline='arming'
    for f in frame_records:
        fields(f,FRAME_KEYS,'unrecognized native frame row')
        n=integer(f['present'],1); a=integer(f['prev'],1); c=integer(f['commit'],a+1)
        tick=integer(f['tick'],prior_tick)
        check(n==last_present+1 and a==last_commit,'omitted, duplicated or noncontiguous native commit')
        last_present,last_commit,prior_tick=n,c,tick
        discipline=f['discipline']
        check(type(discipline)is list and len(set(discipline))==len(discipline)
              and 1<=len(discipline)<=4 and all(x in CONTEXTS for x in discipline) and
              (discipline==['normal'] or 'normal'not in discipline),'incomplete interval discipline')
        state=discipline[0] if discipline==['normal'] else 'excluded'
        coh=group(f['cohort'])
        path=f['path'];check(path in PATHS,'unreported fallback/actual requested owner')
        dr=integer(f['original_draws'],0,65536)
        a_ng,a_hy,a_cpu=(integer(f[x],0,dr) for x in ('gpu_only','mixed','cpu'))
        check(a_ng+a_hy+a_cpu==dr,'original draws not partitioned')
        check((path=='gpu' and a_ng==dr and dr>0) or
              (path=='mixed' and (a_ng or a_hy) and a_ng<dr) or
              (path in ('cpu','cpu-fallback') and a_cpu==dr),'path disagrees with credited original draws')
        for k in ('discarded','upload_bytes'):integer(f[k],0,64<<20)
        free=integer(f['sample_free_bytes'],0,CAP)
        check(free%4096==0,'not a physical page sample (zero is unknown here)')

        s=None; request=f['request']
        if request is not None:
            check(type(request)is list and len(request)==2,'wrong request witness')
            ord_,pa=request;application_request+=1
            check(integer(ord_)==application_request and application_request<=len(reqs),'native write omitted or duplicated')
            exact=e0+application_request
            check(reqs[exact][1]==page(pa),'ambiguous host/native request order/scanout address')
            s=by_epoch.get(exact)
        else:
            # Multiple CPU draws may refresh an already selected page in place.
            # A repeated page without a new tagged write is not a proven flip.
            check(path in ('cpu','cpu-fallback'),'hardware attribution for a commit without a native CRTC transaction')
        same_gpu=bool(s and s['source']=='gl-selected' and path in ('gpu','mixed'))
        same_cpu=bool(s and s['source']=='vga-shared' and path in ('cpu','cpu-fallback'))
        if s:check(same_gpu or same_cpu,'actual selected display path differs from the game ledger')

        idle=0;clock=a
        for r in bounded_records(f['idle']):
            check(type(r)is list and len(r)==3 and r[0]=='scheduled-idle',
                  'an upload, flip, fence, or IO wait cannot be subtracted as intentional pacing')
            l=integer(r[1],clock,c-1); h=integer(r[2],l+1,c);idle+=h-l;clock=h
        work=c-a-idle; check(work>0,'empty charged interval')
        copy=integer(f['copy_ticks'],0,work);retire=integer(f['retire_ticks'],0,work)

        reasons=[]
        if state!='normal':reasons.extend(discipline)
        if previous_discipline!='normal' and state=='normal':reasons.append('after-boundary')
        previous_discipline=state
        if reasons:
            ignored.update(reasons);ignored['excluded_commits']+=1
            continue
        z={**f,'wall_ns':ns(c-a,hz),'scheduled_idle_ns':ns(idle,hz),'charged_ns':ns(work,hz),
           'charged_before_copy_ns':ns(work-copy,hz),'copy_ns':ns(copy,hz),'retire_ns':ns(retire,hz),
           'same_epoch_gpu_swap':same_gpu,'same_epoch_cpu_swap':same_cpu}
        clean.append(z);groups[coh[:3]].append(z)
    check((integer(end['commit'],1),integer(end['present'],1))==(last_commit,last_present)
          and application_request==len(reqs),'native/physical count differs or final proof not sealed')
    check(clean,'no ordinary intervals after exclusions')
    check(ns(last_commit-begin['commit'],hz)<=max_ns,'native measurement exceeds planned bound')
    coverage=fields(raw['memory'],{'physical_cap_bytes','samples','ledger_exhaustive'},'wrong memory witness')
    check(coverage['physical_cap_bytes']==CAP,'not 64 MiB physical configuration')
    # Raw capture cannot elevate itself to total allocator coverage via a bool.
    check(coverage['ledger_exhaustive'] is False,' use an independently qualified complete allocator ledger for peak claims')
    free_by={}
    for row in bounded_records(coverage['samples'],1):
        fields(row,{'phase','free_bytes'},'missing native physical-page sample')
        ph=row['phase'];v=integer(row['free_bytes'],0,CAP)
        check(ph in FREE_PHASES and v%4096==0,'memory sample did not come from physical pages')
        free_by[ph]=min(v,free_by.get(ph,CAP))
    for f in frame_records:
        if f['sample_free_bytes']:
            chk='busy' if f['cohort'][0]=='busy' else 'observer'
            free_by[chk]=min(f['sample_free_bytes'],free_by.get(chk,CAP))
    common=sum(y['same_epoch_gpu_swap']for y in clean)
    cohorts={'|'.join(map(str,k)):cohort_report(v,
        any(f['path'] in ('gpu','mixed') and not f['same_epoch_gpu_swap']for f in v),min_busy) for k,v in groups.items()}
    return {'scope':'one ordinary emulator run, not physical hardware; comparison to different workload is only observational',
        'all_native_commits':len(frame_records),'admitted_commits':len(clean),'excluded_reasons':dict(ignored),
        'actual_device_writes':len(reqs),'epochs_with_successful_compositor_swap':len(by_epoch),
        'synchronized_displayed_gpu_commits':common,'cohorts':cohorts,
        'memory':{'actual_configured_bytes':CAP,'lowest_observed_available':min(free_by.values()),
            'minimum_observed_by_phase':free_by,'phases_without_samples':sorted(FREE_PHASES-free_by.keys()),
            'full_game_peak_proved':False},
        'performance_target_proved':False,'draw_parity_proved_by_metadata':False,'stock_fps':None}

def load(p,s,cap):
    seal(s)
    check(p.is_file() and not p.is_symlink() and 1<=p.stat().st_size<=cap,'unsafe capture extent')
    b=p.read_bytes()
    check(hashlib.sha256(b).hexdigest()==s,'sealed capture or plan changed')
    return json.loads(b)

def main():
    a=argparse.ArgumentParser(description=__doc__)
    for n in ('plan','capture'):a.add_argument(n,type=Path)
    a.add_argument('--plan-sha',required=True);a.add_argument('--capture-sha',required=True)
    o=a.parse_args()
    plan=load(o.plan,o.plan_sha,65536);capture=load(o.capture,o.capture_sha,64<<20)
    check(capture.get('binding',{}).get('preregistered_plan')==o.plan_sha,'run did not use this plan')
    print(json.dumps(joined(capture,plan),indent=2,sort_keys=True))

if __name__=='__main__':main()

