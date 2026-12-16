"""Archived comparison controls; no sample claims native provenance."""
from copy import deepcopy
import unittest
from charge import Guard
from archive import ordinary_vs_logged
def sha(i):return f'{i:064x}'
def inputs():
    p={k:sha(i+7) if k!='paced_hz' else 60 for i,k in enumerate(
      ('game','assets','emulator','xemu_configuration','clock_calibration','audio','paced_hz'))}
    def rows(arm):
        out=[]
        for i in range(120):
            # Candidate has a late CPU-only group under the same workload
            # class and uploads; keep it and the bigger unpaired gate too.
            cohort=['busy-fight',1,164 if i<110 else (71 if arm==1 else 67),2,3,48]
            used=bool(arm and i<100)
            out.append(dict(cohort=cohort,present=i+1,wall_ns=30000000 if not used else 16666000,
                idle_ns=2000000 if not used else 5000000,copy_ns=1000000,gpu_only=5 if used else 0,
                hybrid=1 if used else 0,cpu_only=3 if used else 9,discarded=2 if not used and arm else 0,
                gpu_present=used,uploads=200 if used else 0,render_ready=True,witnessed=True))
        return out
    return (dict(provenance=p,artifact=sha(44),rows=rows(0)),dict(provenance=deepcopy(p),artifact=sha(45),rows=rows(1)))
class Archive(unittest.TestCase):
    def test_retains_unmatched_censorship_and_all_fallback(self):
        a,b=inputs();q=ordinary_vs_logged(a,b);d=q['stage_and_fight_cohorts'];v=d[str(('busy-fight',1,164))]
        self.assertEqual((v['class_sample_count_per_arm'],v['all_candidate_paths']['final_cpu_frames']),(110,10))
        self.assertEqual(v['class_charged_p95_saving_ms'],0)
        self.assertIn(str(('busy-fight',1,71)),d)
        self.assertIn(str(('busy-fight',1,67)),d)
        self.assertFalse(q['may_attribute_gpu_speedup']);self.assertFalse(q['comparison_uses_cpu_guest_rerun'])
    def test_wrong_scope_or_same_artifact(self):
        for bad in ('audio','clock_calibration','emulator','xemu_configuration','game','assets'):
            a,b=inputs();b['provenance'][bad]=sha(742)
            with self.subTest(bad=bad),self.assertRaises(Guard):ordinary_vs_logged(a,b)
        a,b=inputs();b['artifact']=a['artifact']
        with self.assertRaises(Guard):ordinary_vs_logged(a,b)
    def test_stage_transition_cannot_be_forged_by_renaming_fight(self):
        a,b=inputs();b['rows'][0]['cohort'][0]='stage-or-room-boundary'
        with self.assertRaises(Guard):ordinary_vs_logged(a,b)
    def test_readiness_required_not_only_a_wall_marker(self):
        a,b=inputs();b['rows'][4]['render_ready']=False
        with self.assertRaises(Guard):ordinary_vs_logged(a,b)
if __name__=='__main__':unittest.main()
