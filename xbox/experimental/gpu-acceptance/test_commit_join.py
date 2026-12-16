"""Synthetic failure controls for the physical-epoch and native clock reader."""
import copy
import unittest
from commit_join import joined, CAP
from charge import Guard

OWNER0=0x3000000; P0=0x3300000; P1=0x3600000
HERE={'schema':'TMNX-active-plan-v1','minimum_busy':64,'maximum_ns':3*10**9,
      'retained_window_neighbors':1,'native_boundary':'post-real-present-qpc'}
def sample():
    from commit_join import SEAL_FIELDS
    beg=100000; present=30; data=[];last=beg;requests=[];swaps=[]
    program=[
        (10000,'arming','cpu',None,0,None),
        (16000,'normal','gpu',P0,0,'gl-selected'),
        (22000,'normal','gpu',P1,3000,None),
        (16000,'normal','cpu-fallback',OWNER0,8000,'vga-shared'),
        (950000,'parity-readback','cpu',None,0,None),
        (22000,'normal','gpu',P0,5000,'gl-selected'),
        (17000,'normal','mixed',P1,0,'gl-selected'),
        (16000,'normal','cpu-fallback',OWNER0,5000,'vga-shared')]
    for j,(period,discipline,path,owner,pace,origin) in enumerate(program):
        at=j*100000000+100
        idx=None
        if owner is not None:
            n=len(requests)+1;idx=[n,owner]
            requests.append(dict(epoch=50+n,host_ns=at+10,owner=owner))
        if origin:swaps.append(dict(sequence=101+len(swaps),host_ns=at+20,source=origin,
                                     epoch=50+len(requests),owner=owner))
        else:swaps.append(dict(sequence=101+len(swaps),host_ns=at+20,source='unknown',
                              epoch=None,owner=None))
        g,h,c={'gpu':(10,0,0),'mixed':(3,3,4),'cpu-fallback':(0,0,10),'cpu':(0,0,10)}[path]
        end=last+period
        r={'present':present+j+1,'tick':400+j,'prev':last,'commit':end,
           'idle':[['scheduled-idle',end-pace,end]]if pace else[],
           'discipline':[discipline],'request':idx,'cohort':['busy',1,164,2,3,91],
           'path':path,'original_draws':10,'gpu_only':g,'mixed':h,'cpu':c,
           'discarded':9 if path=='cpu-fallback' else 0,'upload_bytes':8192 if path=='mixed' else 0,
           'copy_ticks':1000,'retire_ticks':1000 if path in ('mixed','gpu') else 0,
           'sample_free_bytes':20000*1024}
        last=end;data.append(r)
    return {'schema':'TMNX-active-window-v1','binding':{k:'a'*64 for k in SEAL_FIELDS},
        'native':{'clock_hz':10**6,'completed':True,'dropped':0,'buffered_only':True,
                  'begin':{'commit':beg,'present':present,'held_at_anchor':True,'base_owner':OWNER0},
                  'end':{'commit':last,'present':present+len(data),'held_at_anchor':True,'base_owner':OWNER0},
                  'frames':data},
        'external':{'capture_kind':'display-metadata-only','completed':True,'dropped':0,
                    'first':{'host_ns':1,'epoch':50,'owner':OWNER0,'serial_barrier':True,'stable_swaps':2},
                    'last':{'host_ns':900000000,'epoch':50+len(requests),'owner':OWNER0,
                            'serial_barrier':True,'stable_swaps':2},
                    'requests':requests,'swaps':swaps},
        'memory':{'physical_cap_bytes':CAP,'ledger_exhaustive':False,
                  'samples':[{'phase':'menu','free_bytes':23<<20},{'phase':'entry-load','free_bytes':18<<20}]}}

class Controls(unittest.TestCase):
    def test_whole_window_and_keep_cpu_fallback(self):
        r=joined(sample(),HERE)
        self.assertEqual(r['admitted_commits'],4)
        self.assertEqual(r['excluded_reasons'],{
            'arming':1,'excluded_commits':4,'after-boundary':2,'parity-readback':1})
        cats=r['cohorts']['busy|1|164']
        self.assertEqual(cats['all_clean_native_commits']['wall_ns']['worst_ms'],22)
        self.assertEqual(cats['all_clean_native_commits']['charged_ns']['p95_ms'],19)
        self.assertEqual(cats['all_clean_native_commits']['charged_before_copy_ns']['p95_ms'],18)
        self.assertEqual(cats['path_counts']['cpu-fallback_commits'],2)
        self.assertEqual(cats['path_counts']['discarded_attempts'],18)
        self.assertEqual(cats['path_counts']['not_synchronized_gpu_commits'],1)
        self.assertEqual(r['synchronized_displayed_gpu_commits'],1)
        self.assertEqual(cats['independently_shown_gpu_commits']['charged_ns']['p95_ms'],17)
        self.assertFalse(cats['closed_cohort_count_at_least_minimum'])
        self.assertFalse(r['performance_target_proved'])
        self.assertEqual(r['memory']['lowest_observed_available'],18<<20)
        self.assertFalse(r['memory']['full_game_peak_proved'])
    def test_same_backing_different_epoch_only_one_observed(self):
        r=sample(); vv=r['external']['requests']; vv[1]['owner']=vv[0]['owner']
        r['native']['frames'][2]['request'][1]=vv[0]['owner']
        a=joined(r,HERE)
        self.assertEqual(a['synchronized_displayed_gpu_commits'],1)
        self.assertEqual(a['cohorts']['busy|1|164']['path_counts']['not_synchronized_gpu_commits'],1)
    def test_gpu_fallback_upload_and_retire_charged(self):
        a=sample()
        a['native']['frames'][6]['retire_ticks']=14000
        z=joined(a,HERE)['cohorts']['busy|1|164']
        self.assertEqual(z['all_clean_native_commits']['retire_ns']['worst_ms'],14)
        self.assertEqual(z['path_counts']['upload_bytes'],8192)
        self.assertEqual(z['all_clean_native_commits']['charged_ns']['p95_ms'],19)
    def check_failure(self,mut,reason):
        a=sample();mut(a)
        with self.assertRaisesRegex(Guard,reason):joined(a,HERE)
    def test_device_gap(self):
        self.check_failure(lambda a:a['external']['requests'].pop(1),'CRTC requests')
    def test_epoch_owner_pair(self):
        self.check_failure(lambda a:a['external']['swaps'][6].update(owner=P0),'wrong or future')
    def test_unknown_claim(self):
        self.check_failure(lambda a:a['external']['swaps'][2].update(owner=P0),'invented')
    def test_path_attribution(self):
        self.check_failure(lambda a:a['external']['swaps'][6].update(source='vga-shared'),'actual selected')
    def test_gap_in_application_presents(self):
        self.check_failure(lambda a:a['native']['frames'].pop(4),'native commit')
    def test_cannot_skip_expensive_fallback(self):
        self.check_failure(lambda a:a['native']['frames'][3].update(discarded=-1),'invalid integer')
    def test_cannot_invent_gpu_without_switch(self):
        self.check_failure(lambda a:a['native']['frames'][2].update(request=None),'without a native CRTC')
    def test_cannot_invent_relative_clock_alignment(self):
        self.check_failure(lambda a:a['external']['first'].update(stable_swaps=1),'ambiguous clock')
    def test_cannot_subtract_vblank_dma_wait(self):
        self.check_failure(lambda a:a['native']['frames'][2]['idle'][0].__setitem__(0,'scheduled-dma'),
                           'cannot be subtracted')
    def test_incomplete_native_ring(self):
        self.check_failure(lambda a:a['native'].update(dropped=1),'trace overflow')
    def test_incomplete_host_ring(self):
        self.check_failure(lambda a:a['external'].update(dropped=1),'external capture')
    def test_outside_window_capture(self):
        self.check_failure(lambda a:a['external']['swaps'][0].update(host_ns=0),'invalid integer')
    def test_handoff_owner_bound(self):
        self.check_failure(lambda a:a['native']['end'].update(base_owner=P1),'disagrees on a phase anchor')
    def test_wrong_ram(self):
        self.check_failure(lambda a:a['memory'].update(physical_cap_bytes=2*CAP),'not 64 MiB')
    def test_no_coverage_self_certification(self):
        self.check_failure(lambda a:a['memory'].update(ledger_exhaustive=True),'qualified complete')
    def test_synthetic_does_not_admit_parity(self):
        report=joined(sample(),HERE)
        self.assertFalse(report['draw_parity_proved_by_metadata'])
        self.assertIsNone(report['stock_fps'])
    def test_reordered_same_address_witness(self):
        self.check_failure(lambda a:a['external']['swaps'][6].update(epoch=51,owner=P0,source='gl-selected'),
                           'stale, wrong')

if __name__=='__main__':unittest.main()

