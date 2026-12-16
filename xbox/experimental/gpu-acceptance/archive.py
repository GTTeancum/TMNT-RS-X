"""Archived CPU vs one future GPU-only run; observational, never matched-draw proof."""
from collections import Counter,defaultdict
from charge import check,integer,q,seal
# All costs below are integer ns from their own calibrated native meter.
F={'cohort','present','wall_ns','idle_ns','copy_ns','gpu_only','hybrid','cpu_only','discarded',
   'gpu_present','uploads','render_ready','witnessed'}
def index(rows,arm):
    check(type(rows)is list and 0<len(rows)<=32768,'missing or unbounded sealed observations')
    out=[];old=-1
    for r in rows:
        check(type(r)is dict and set(r)==F,'unexpected archived comparison record')
        p=integer(r['present'],1);check(old<p,'missing order or repeat');old=p
        c=r['cohort'];check(type(c)in (tuple,list) and len(c)==6,'cohort identity needs phase, episode, gate, wave, enemies, and camera bin')
        phase,e,g,w,n,x=c
        check(phase in ('busy-fight','stage-or-room-boundary'),'unknown original source phase')
        integer(e,1,16);integer(g,-1);integer(w,-1);integer(n,0,1000);integer(x,-65536,65536)
        if phase=='busy-fight':check(g>=0 and n>=2,'not a natural busy fight')
        else:check(g==-1,'transition requires its native independent source boundary')
        check(r['render_ready'] is True and r['witnessed'] is True,'needs verified independent native/present authority, not a wall sample alone')
        work=integer(r['wall_ns'],1)-integer(r['idle_ns'])
        integer(work,1);integer(r['copy_ns'],0,work)
        for k in ('gpu_only','hybrid','cpu_only','discarded','uploads'):integer(r[k])
        check(type(r['gpu_present'])is bool,'invalid output owner')
        check(r['gpu_present']or not(r['gpu_only'] or r['hybrid']),'GPU draw claimed without displayed GPU result')
        if arm=='archived-packed':
            check(not any(r[k]for k in ('gpu_only','hybrid','discarded','gpu_present','uploads')),'wrong CPU archive arm')
        else:check(arm=='one-gpu','wrong candidate arm')
        out.append((tuple(c),work,r))
    return out
def stats(rows):
    if not rows:return None
    def get(v):
        return [round(q(v,a,100)/1e6,6)for a in (50,95,99,100)]
    return dict(n=len(rows),wall_ms_p50_p95_p99_worst=get([r[2]['wall_ns']for r in rows]),
        charged_ms_p50_p95_p99_worst=get([r[1]for r in rows]),copy_ms_p50_p95_p99_worst=get([r[2]['copy_ns']for r in rows]),
        pre_copy_ms_p50_p95_p99_worst=get([r[1]-r[2]['copy_ns']for r in rows]))
def subsample(seq,n):
    return [seq[(2*i+1)*len(seq)//(2*n)] for i in range(n)]

PROVENANCE={'game','assets','emulator','xemu_configuration','clock_calibration','audio','paced_hz'}
def ordinary_vs_logged(cpu, gpu):
    """Projection of qualified rows from real governors. Not native admission; no CPU re-run."""
    check(type(cpu)is dict and type(gpu)is dict and set(cpu)==set(gpu)=={'provenance','artifact','rows'},'invalid archive contract')
    check(type(cpu['provenance'])is dict and set(cpu['provenance'])==PROVENANCE
       and cpu['provenance']==gpu['provenance'],'asset, audio, native clock, game or machine settings differed')
    check(cpu['provenance']['paced_hz']==60,'unexpected target display/tick schedule')
    for k,v in cpu['provenance'].items():
        if k!='paced_hz':seal(v)
    check(seal(cpu['artifact'])!=seal(gpu['artifact']),'do not substitute the same recording in both arms')
    a=index(cpu['rows'],'archived-packed'); b=index(gpu['rows'],'one-gpu')
    groups=defaultdict(lambda:[[],[]]);strata=defaultdict(lambda:[[],[]])
    for arm,rows in enumerate((a,b)):
        for q0 in rows:
            k=q0[0];groups[k[:3]][arm].append(q0);strata[k][arm].append(q0)
    view={}
    for k,(u,v) in groups.items():
        rc=[];rg=[];ks=[]
        for kk,(ac,bg) in sorted(strata.items()):
            if kk[:3]!=k:continue
            n=min(len(ac),len(bg))
            if n<8:continue
            rc+=subsample(ac,n);rg+=subsample(bg,n);ks.append((kk,n))
        paths=Counter()
        for q0 in v:
            r=q0[2]
            paths['gpu_only_draws']+=r['gpu_only'];paths['mixed_draws']+=r['hybrid']
            paths['cpu_only_draws']+=r['cpu_only'];paths['discarded_hw_attempts']+=r['discarded']
            paths['final_gpu_frames']+=int(r['gpu_present']);paths['final_cpu_frames']+=int(not r['gpu_present'])
            paths['upload_frames']+=int(r['uploads']>0)
        s,t=stats(rc),stats(rg)
        delta=None if not s else round(s['charged_ms_p50_p95_p99_worst'][1]-t['charged_ms_p50_p95_p99_worst'][1],6)
        view[str(k)]=dict(all_cpu_observed=stats(u),all_gpu_observed=stats(v),class_sample_count_per_arm=len(rc),
                         class_conditioned_packed=s,class_conditioned_candidate=t,class_charged_p95_saving_ms=delta,
                         qualified_for_description=len(rc)>=24,ordered_work_matched=False,strata=ks,all_candidate_paths=dict(paths))
    return {'scope':'archived packed CPU vs one GPU run; same native source phase classes where sufficient; different actor/draw work possible',
            'comparison_uses_cpu_guest_rerun':False,'may_attribute_gpu_speedup':False,'stage_and_fight_cohorts':view,'stock_fps':None}
