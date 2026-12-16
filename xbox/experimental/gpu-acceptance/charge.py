"""Host-only normalized QA model, not a native producer/admission source."""
from collections import Counter
from dataclasses import dataclass
from fractions import Fraction
import hashlib
import re
import statistics

class Guard(ValueError): pass
def check(ok, why):
    if not ok: raise Guard(why)
def integer(n, lo=0, hi=(1<<63)-1):
    check(type(n) is int and lo<=n<=hi, 'invalid integer')
    return n
def seal(s):
    check(type(s) is str and re.fullmatch(r'[0-9a-f]{64}',s) is not None, 'invalid sha256')
    return s
def boolean(x):
    check(type(x) is bool, 'invalid boolean')
    return x

@dataclass(frozen=True)
class Frame:
    key: tuple
    origin_draws: int
    work_id: str
    game_id: str
    input_id: str
    present: int
    prev: int
    commit: int
    wall: int
    idle: int
    charge: int
    copy: int
    pre_copy: int
    retire: int
    gpu_draw: int
    mixed_draw: int
    fallback: int
    discarded: int
    output: bool
    upload: int
    ram_kib: int

FIELDS={'key','work_id','game_id','input_id','present','prev_commit','commit','idle',
        'copy','retire','origin_draws','gpu_draw','mixed_draw','fallback_draw','discarded_gpu_draw',
        'gpu_visible','upload_bytes','ram_kib'}
# key fields: episode, visit, original gate, wave, sim tick, render ordinal within tick.
def model_frame(r, arm):
    check(type(r) is dict and set(r)==FIELDS, 'unexpected frame fields')
    k=r['key']
    check(type(k) in (tuple,list) and len(k)==6, 'frame key required')
    ep,visit,g,wave,tick,show=(integer(v,-1 if i in (2,3) else 0)for i,v in enumerate(k))
    check(ep>0 and visit>0 and tick>0, 'not an identified original stage frame')
    a,b=[integer(r[z],1) for z in ('prev_commit','commit')];check(a<b,'backwards native commit')
    idle=r['idle']
    check(type(idle) in (list,tuple)and len(idle)<=4,'unbounded idle bins')
    idle_ticks=0;prior=a
    for bin in idle:
        check(type(bin) in (list,tuple)and len(bin)==3 and bin[0]=='scheduled_idle', 'cannot subtract a fence, upload, IO, or mixed flip wait')
        y,z=map(integer,bin[1:])
        check(prior<=y<z<=b,'idle intervals overlap or leave their present window')
        idle_ticks+=z-y;prior=z
    wall=b-a;work=wall-idle_ticks;check(work>0,'no charged work')
    copy=integer(r['copy'],0,work);retire=integer(r['retire'],0,work)
    base=integer(r['origin_draws'],0,65536)
    gpu,mix,fall=[integer(r[n],0,base)for n in ('gpu_draw','mixed_draw','fallback_draw')]
    loss=integer(r['discarded_gpu_draw'],0,base*8)
    visible=boolean(r['gpu_visible'])
    check(gpu+mix+fall==base,'unaccounted original draws; emitted packets are not original draws')
    check(visible or (not gpu and not mix),'GPU draw attribution without final displayed GPU owner')
    if arm=='packed':
        check(not (gpu or mix or loss or visible or r['upload_bytes'] or retire),'GPU costs in CPU-only reference')
    else:check(arm=='nv2a','unknown backend')
    return Frame((ep,visit,g,wave,tick,show),base,seal(r['work_id']),seal(r['game_id']),seal(r['input_id']),
                 integer(r['present'],1),a,b,wall,idle_ticks,work,copy,work-copy,retire,gpu,mix,fall,loss,visible,
                 integer(r['upload_bytes']),integer(r['ram_kib'],0,65536))
def ns(t,hz): return Fraction(t)*10**9/hz
def q(a,n,d):
    check(bool(a),'empty timing cohort')
    x=sorted(a)
    return x[(len(x)*n+d-1)//d-1]
def distribution(rows,hz):
    def desc(attr):
        v=[getattr(r,attr)for r in rows]
        return {'p50_ms':round(float(ns(statistics.median(v),hz))/1e6,6),
                'p95_ms':round(float(ns(q(v,95,100),hz))/1e6,6),
                'p99_ms':round(float(ns(q(v,99,100),hz))/1e6,6),
                'worst_ms':round(float(ns(max(v),hz))/1e6,6)}
    return {'n':len(rows),**{k:desc(k)for k in ('wall','idle','charge','copy','pre_copy','retire')}}
LINEAGE={'xbe','game_objects','renderer_objects','audio_objects','assets','environment','emulator','clock',
         'work_schema','input_transcript','cadence','sample_plan','patch_object'}
def lineage(r, shared):
    check(type(r)is dict and set(r)==LINEAGE,'unexpected pair provenance')
    for k,v in r.items():
        if k!='cadence':seal(v)
    check(r['cadence']==60,'original 60 Hz pacing required for this experiment')
    check(r['sample_plan']==shared,'plan substituted after acquisition')
    return r
def model_compare(cpu,gpu,plan):
    """Compare synthetic or independently normalized records; never certify native evidence."""
    check(type(plan)is dict and set(plan)=={'clock_hz','frames','plan_id','goal_us','minimum_per_fight'},'wrong paired plan')
    p=seal(plan['plan_id']);hz=integer(plan['clock_hz'],1000)
    goal=integer(plan['goal_us'],1,100000);min_frames=integer(plan['minimum_per_fight'],24,4096)
    check(type(plan['frames'])is list and len(plan['frames'])>=min_frames,'empty or undersampled plan')
    check(len(plan['frames'])<=32768,'plan exceeds bounded observer')
    a,b=[] ,[]
    for role,arm,res in (('packed',cpu,a),('nv2a',gpu,b)):
        check(type(arm)is dict and set(arm)=={'arm','lineage','memory_kib','frames'},'wrong bundle shape')
        check(role==arm['arm'] and arm['memory_kib']==65536,'not the intended original memory/arm')
        lineage(arm['lineage'],p)
        check(type(arm['frames'])is list and len(arm['frames'])==len(plan['frames']),'a selected/dropped frame was omitted')
        for idx,r in enumerate(arm['frames']):
            z=model_frame(r,role)
            check(z.key==tuple(plan['frames'][idx]),'different precommitted opportunity')
            if idx:
                q0=res[-1]
                check(z.key[:2]>q0.key[:2] or (z.key[:2]==q0.key[:2] and z.key[-2:]>q0.key[-2:]),
                      'repeated or regressing logical update')
                check(z.present>q0.present and z.prev>=q0.commit,'present windows overlap or reverse')
                if z.present==q0.present+1:check(z.prev==q0.commit,'mismatched prior physical commit')
            res.append(z)
    ca,ga=cpu['lineage'],gpu['lineage']
    changes={'xbe','renderer_objects','patch_object'}
    check({k for k in LINEAGE if ca[k]!=ga[k]}==changes,'non-renderer source or environment differed')
    groups={}
    for x,y in zip(a,b):
        check((x.work_id,x.game_id,x.input_id,x.origin_draws)==(y.work_id,y.game_id,y.input_id,y.origin_draws),
              'ordered work, original gameplay/input, or original draw total changed')
        groups.setdefault(x.key[:3],([],[]));u,v=groups[x.key[:3]];u.append(x);v.append(y)
    d={}
    for k,(u,v) in groups.items():
        game_gate=k[2]>=0
        before,after=distribution(u,hz),distribution(v,hz)
        savings=q([z.charge for z in u],95,100)-q([z.charge for z in v],95,100)
        # Keep CPU-only/failed/fallback frames in the distribution. Report
        # the actual surviving path independently of elapsed improvement.
        c=Counter()
        for z in v:
            c['gpu_draw']+=z.gpu_draw;c['hybrid_draw']+=z.mixed_draw;c['fallback_draw']+=z.fallback
            c['planning_or_submission_discarded_draws']+=z.discarded
            c['gpu_final_frames']+=int(z.output)
            c['cpu_final_frames']+=int(not z.output)
            c['upload_frames']+=int(z.upload>0)
        enough=len(v)>=min_frames
        d[':'.join(map(str,k))]={'fight':game_gate,'enough_source_opportunities':enough,'cpu':before,'nv2a':after,
           'charge_p95_saving_ms':round(float(ns(savings,hz))/1e6,6),
           'candidate_path_counts':dict(c),'timing_meets_configured_threshold':enough and savings*10**6>=goal*hz,
           'all_final_frames_gpu_owned':c['gpu_final_frames']==len(v),
           'all_draws_gpu_only':c['gpu_draw']==sum(z.origin_draws for z in v),
           'available_ram_samples_kib':
               {role:min((z.ram_kib for z in q0 if z.ram_kib>0),default=None)for role,q0 in (('packed',u),('nv2a',v))}}
    return {'scope':'normalized model only; independent executed source, lossless frames, exact pixels, and full memory audit required',
            'minimum_per_fight':min_frames,'goal_us':goal,'gates':d,'native_timing_admitted':False,'stock_fps':None}
