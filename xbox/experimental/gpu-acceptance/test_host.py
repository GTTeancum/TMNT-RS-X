"""Synthetic falsification tests only. No title data, target or emulator."""
import copy
import unittest
from charge import Guard,model_compare,model_frame
from optical import optical_equal,rgb_output,memory_model,HARD_CAP,RGBA,PPM

def sha(n):
    return f'{n:064x}'
def objects():
    shape=('xbe','game_objects','renderer_objects','audio_objects','assets','environment','emulator','clock',
           'work_schema','input_transcript','cadence','sample_plan','patch_object')
    out={k:sha(10+n) for n,k in enumerate(shape)};out['cadence']=60;return out
def row(i, prev, wall, idle, owner='packed'):
    last=prev+wall
    raw={'key':[1,1,164,2,i+1,0],'work_id':sha(61+i),'game_id':sha(81+i),'input_id':sha(i+33),
         'present':i+1,'prev_commit':prev,'commit':last,'idle':[['scheduled_idle',last-idle,last]]if idle else [],
         'copy':90,'retire':0,'origin_draws':16,'gpu_draw':0,'mixed_draw':0,'fallback_draw':16,'discarded_gpu_draw':0,
         'gpu_visible':False,'upload_bytes':0,'ram_kib':19800}
    if owner=='nv2a':
        raw.update(retire=410,gpu_draw=8,mixed_draw=3,fallback_draw=5,gpu_visible=True)
    return raw
def pair(n=100):
    u,v=[],[]
    ca,ga=objects(),objects()
    for name,key in (('xbe',900),('renderer_objects',901),('patch_object',902)):ga[name]=sha(key)
    c=g=100
    for i in range(n):
        # Wall p95 is 30 and intentional wait p95 is 20, so subtracting the
        # two percentiles lies. Direct charged work p95 is actually 20 ms.
        x=row(i,c,30000 if i>=94 else 20000,20000 if i>=94 else 0)
        y=row(i,g,20000,11000,'nv2a')
        u.append(x);v.append(y);c=x['commit'];g=y['commit']
    def arm(r,l,f):return dict(arm=r,lineage=l,memory_kib=65536,frames=f)
    p={'clock_hz':1000000,'frames':[r['key'].copy()for r in u],'plan_id':ca['sample_plan'],'minimum_per_fight':24,'goal_us':10000}
    return arm('packed',ca,u),arm('nv2a',ga,v),p
def view(x):
    return x['gates']['1:1:164']

class Charge(unittest.TestCase):
    def test_direct_interval_not_difference_of_percentiles(self):
        u,v,p=pair();r=model_compare(u,v,p);g=view(r)
        self.assertEqual((g['cpu']['wall']['p95_ms'],g['cpu']['idle']['p95_ms'],g['cpu']['charge']['p95_ms']),(30,20,20))
        self.assertEqual(g['charge_p95_saving_ms'],11)
        self.assertTrue(g['timing_meets_configured_threshold'])
        self.assertFalse(r['native_timing_admitted'])
        self.assertIsNone(r['stock_fps'])
    def test_fallback_kept_in_p95_even_when_it_fails_milestone(self):
        u,v,p=pair()
        for r in v['frames'][94:]:r.update(idle=[],gpu_visible=False,gpu_draw=0,mixed_draw=0,fallback_draw=16,discarded_gpu_draw=7)
        g=view(model_compare(u,v,p))
        self.assertFalse(g['timing_meets_configured_threshold'])
        self.assertEqual(g['nv2a']['n'],100)
        self.assertEqual(g['candidate_path_counts']['cpu_final_frames'],6)
        self.assertEqual(g['candidate_path_counts']['planning_or_submission_discarded_draws'],42)
    def test_required_fence_is_never_a_subtracted_wait(self):
        u,v,p=pair();v['frames'][0]['idle'][0][0]='retire'
        with self.assertRaises(Guard):model_compare(u,v,p)
    def test_overlapping_waits_rejected(self):
        r=pair()[1]['frames'][0]
        r['idle'].append(r['idle'][0].copy())
        with self.assertRaises(Guard):model_frame(r,'nv2a')
    def test_wait_off_end_rejected(self):
        r=pair()[1]['frames'][0]
        r['idle'][0][2]=r['commit']+1
        with self.assertRaises(Guard):model_frame(r,'nv2a')
    def test_copy_cant_exceed_charged(self):
        r=pair()[1]['frames'][0];r['copy']=10000
        with self.assertRaises(Guard):model_frame(r,'nv2a')
    def test_changed_original_source_or_asset_fails(self):
        for key in ('game_objects','audio_objects','assets','emulator','environment','clock','work_schema','input_transcript'):
            u,v,p=pair();v['lineage'][key]=sha(999)
            with self.subTest(key=key), self.assertRaises(Guard):model_compare(u,v,p)
    def test_changed_logical_work_or_input_fails_even_at_same_render_no(self):
        for key in ('work_id','game_id','input_id'):
            u,v,p=pair();v['frames'][7][key]=sha(900)
            with self.subTest(key=key), self.assertRaises(Guard):model_compare(u,v,p)
    def test_missing_opportunity_cannot_be_censored(self):
        u,v,p=pair();v['frames'].pop(20)
        with self.assertRaises(Guard):model_compare(u,v,p)
    def test_duplicate_native_identity_rejected_even_if_plan_duplicates(self):
        u,v,p=pair()
        p['frames'][8]=p['frames'][7].copy()
        for a in (u,v):a['frames'][8]['key']=p['frames'][8].copy()
        with self.assertRaises(Guard):model_compare(u,v,p)
    def test_60hz_and_64mib_checks(self):
        for target in (85,120):
            u,v,p=pair();v['lineage']['cadence']=target
            with self.assertRaises(Guard):model_compare(u,v,p)
        u,v,p=pair();v['memory_kib']=131072
        with self.assertRaises(Guard):model_compare(u,v,p)
    def test_cpu_final_does_not_support_gpu_credited_draws(self):
        r=pair()[1]['frames'][0];r['gpu_visible']=False
        with self.assertRaises(Guard):model_frame(r,'nv2a')
    def test_draw_partition_does_not_forget_alpha_cpu_patch(self):
        r=pair()[1]['frames'][0];r['gpu_draw']+=1
        with self.assertRaises(Guard):model_frame(r,'nv2a')
    def test_cpu_flush_or_clock_gap_rejected(self):
        u,v,p=pair();v['frames'][2]['prev_commit']+=1
        with self.assertRaises(Guard):model_compare(u,v,p)

class Proof(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.r=bytes((i*53+(i>>6)*11)&255 for i in range(RGBA))
        cls.z=(0x00efab11).to_bytes(4,'little')*(RGBA//4)
        cls.ppm=rgb_output(cls.r)
    def test_exact_logical_and_real_screen_planes_model(self):
        m=optical_equal((self.r,self.z),(self.r,self.z),self.ppm,self.ppm)
        self.assertEqual((m['logical_words_compared_each_plane'],m['display_pixels_compared']),(96000,307200))
        self.assertFalse(m['attested_independent_external_capture'])
        self.assertEqual(self.ppm[len(PPM):len(PPM)+3],bytes(3))
        self.assertEqual(self.ppm[len(PPM)+48*640*3:len(PPM)+48*640*3+3],self.r[:3])
    def test_changed_alpha_rejected_even_if_rgb_same(self):
        b=bytearray(self.r);b[3]^=1
        with self.assertRaises(Guard):optical_equal((self.r,self.z),(bytes(b),self.z),self.ppm,self.ppm)
    def test_depth_not_accepted_from_identical_screenshot(self):
        b=bytearray(self.z);b[0]^=1
        with self.assertRaises(Guard):optical_equal((self.r,self.z),(self.r,bytes(b)),self.ppm,self.ppm)
    def test_native_depth_padding_rejected(self):
        b=bytearray(self.z);b[3]=255
        with self.assertRaises(Guard):optical_equal((self.r,bytes(b)),(self.r,bytes(b)),self.ppm,self.ppm)
    def test_stale_physical_frame_or_bad_bars_fails(self):
        b=bytearray(self.ppm);b[len(PPM)]^=1
        with self.assertRaises(Guard):optical_equal((self.r,self.z),(self.r,self.z),self.ppm,bytes(b))
    def test_memory_transient_overlap_cannot_be_ignored(self):
        seed=HARD_CAP-10000
        with self.assertRaises(Guard):memory_model(HARD_CAP,seed,[('reserve','staging','load',6000,4001)])
        r=memory_model(HARD_CAP,seed,[('reserve','texture','load',6000,4000),('release','texture','exit',0,0)])
        self.assertEqual(r['computed_peak_bytes'],HARD_CAP)
        self.assertFalse(r['native_allocator_coverage_verified'])
    def test_memory_check_stop_on_unknown_or_missing_retirement(self):
        for s in ([('release','texture','exit',0,0)],[('reserve','unknown','load',100,0)],
                  [('write','fb','game',0,0)]):
            with self.assertRaises(ValueError):memory_model(HARD_CAP,HARD_CAP//2,s)

if __name__ == '__main__':unittest.main()
