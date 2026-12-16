"""Controls for wire, independent raw math and selected-frame models."""
import hashlib
from copy import deepcopy
from functools import lru_cache
import unittest

from admission import attempt, selected
from blend_raw import Slab, agree, dest_seed, independent_reference, map_case
from blend_serial import LOGICAL, PREFIX, SCRATCH, SCHEDULE, W, H, parse
from charge import Guard


def sha(bytes_):
    return hashlib.sha256(bytes_).hexdigest()


def wire(status=0):
    raw = [f"begin|cases=14|logical_bytes={LOGICAL}|scratch={SCRATCH}|free=57000000"]
    # Replace with a physically page-aligned count.
    raw[0] = raw[0].replace("57000000", "57016320")
    for m,a in SCHEDULE:
        stem = f"mode={m}|alpha={a}"
        if m == 0:
            raw.append(f"case|{stem}|valid=0|diff=1,1,1,256|cross=0,0,0,0|fit=0,0,0|corrected=0,0,0")
            continue
        raw.append(f"case|{stem}|valid=1|diff=2,0,0,0|cross=0,0,0,0|fit=255,256,256|corrected=1,0,0")
        for lane in range(3):
            v = list(range(256))
            if lane==0:
                v[1]=256
                v[2]=1
            for o in range(0, W, 16):
                raw.append(f"row|{stem}|lane={lane}|offset={o}|rgb="+"".join(f"{x:03x}" for x in v[o:o+16]))
    raw += ["end|completed=14|valid=7|rows=336|owner_unchanged=1", f"exit|status={status}"]
    return b"synthetic host test banner\n"+b"".join(PREFIX+line.encode()+b"\r\n" for line in raw)


class Serial(unittest.TestCase):
    def test_full_diagnostic_input_not_a_provider(self):
        r, rows = parse(wire(), sha(wire()))
        self.assertEqual((r["case_count"], r["structurally_accepted_cases"]), (14, 7))
        self.assertFalse(r["runtime_provider_authorized"])
        self.assertFalse(r["native_raw_output_independently_verified"])
        self.assertEqual(rows[7]["map"][0][1:3], (256,1))

    def reject(self, d, reason, digest=None):
        with self.assertRaisesRegex(Guard, reason):
            parse(d, digest or sha(d))

    def test_digest_catches_file_substitution(self):
        self.reject(wire()+b"new boot\n", "readback SHA", sha(wire()))

    def test_missing_or_doubled_schedule(self):
        d=wire().replace(b"mode=0|alpha=127|valid=0",b"mode=0|alpha=1|valid=0",1)
        self.reject(d,"reordered mode/alpha")
        self.reject(wire().replace(b"lane=0|offset=0",b"lane=0|offset=16",1), "reordered map row")

    def test_list_counts_and_cap(self):
        self.reject(wire().replace(b"rgb=000100",b"rgb=000101",1), "invalid native component")
        self.reject(wire().replace(b"rgb=000100",b"rgb=000001",1), "lane summary")
        self.reject(wire().replace(b"rows=336",b"rows=335",1), "final totals")
        self.reject(wire().replace(b"logical_bytes=786432",b"logical_bytes=768000",1), "probe footprint")

    def test_cannot_qualify_bad_alpha_coupling_or_count(self):
        self.reject(wire().replace(b"cross=0,0,0,0",b"cross=0,0,0,1",8)
                    .replace(b"valid=0",b"valid=1",1), "structural native check")
        self.reject(wire().replace(b"diff=2,0,0,0",b"diff=0,0,0,0",1), "identity LUT contradicts")
        self.reject(wire().replace(b"diff=1,1,1,256",b"diff=1,1,1,3",1), "impossible discrepancy")

    def test_tail_wrong_owner_or_early_failure(self):
        self.reject(wire()[:-2], "incomplete terminal")
        self.reject(wire().replace(b"owner_unchanged=1",b"owner_unchanged=0"), "changed scanout owner")
        self.reject(wire(5), "native exit 5")
        self.reject(PREFIX+b"fault|mode=0|alpha=1|half=0|seed_diff=5|depth_diff=3\n"+
                    PREFIX+b"exit|status=4\n", "seed_diff=5 depth_diff=3")
        self.reject(wire().replace(PREFIX+b"exit|",b"spliced "+PREFIX+b"exit|"), "spliced")
        self.reject(wire()+PREFIX+b"exit|status=0\n", "duplicate final exit")


@lru_cache(maxsize=4)
def synthetic(mode, alpha, mismatch=None):
    # This fixture does not call the checker’s mathematical reference to
    # make the RGB table. It computes the scalar quotient/remainder and a
    # deliberately artificial lane-0 lookup permutation when requested.
    def rounded(src,d):
        q,r=divmod(src*(255 if mode else alpha)+d*(255-alpha),255)
        return min(255,q+int(r>127))
    col=[[rounded(s,d) for s in range(W)] for d in range(2*H)]
    z = b"\xc3\x90\x31\x59"*(W*H)
    res={}
    for h in (0,1):
        for decor in (False,True):
            p=bytearray()
            for y in range(h*H,(h+1)*H):
                for x in range(W):
                    for l in range(4):
                        d=y^(l*19 if decor else 0)
                        s=alpha if l==3 else (x+(l*53 if decor else 0))%W
                        rule=(s-1)%W if mismatch=="permute" and l==0 else s
                        p.append(col[d][rule])
            res[(h,decor)]=Slab(dest_seed(h,decor),bytes(p),z,z)
    return res


class Math(unittest.TestCase):
    def test_independent_full_slab_reproduces_exact_identity(self):
        mode, a=1,127
        r=map_case(mode,a,synthetic(mode,a))
        self.assertEqual(r["diff_bgra"],(0,0,0,0))
        self.assertEqual(r["map"],(tuple(range(W)),)*3)
        self.assertFalse(r["native_acquisition_verified"])

    def test_requires_both_halves_and_cross_validation(self):
        mode, a=1,127
        states=synthetic(mode,a)
        subset=dict(states);del subset[(1,False)]
        with self.assertRaisesRegex(Guard,"both ramps"):
            map_case(mode,a,subset)
        key=(1,True); s=states[key]; spare=dict(states)
        p=bytes([s.shaded_argb_le[0]^1])+s.shaded_argb_le[1:]
        spare[key]=Slab(s.seed_argb_le,p,s.before_d24s8_le,s.after_d24s8_le)
        r=map_case(mode,a,spare)
        self.assertEqual(r["cross_bgra"],(1,0,0,0))
        self.assertEqual(r["map"],())

    def test_seed_alpha_and_stencil_cannot_be_dropped(self):
        key=(0,False)
        for broken in ("seed","stencil"):
            spare=dict(synthetic(1,127)); s=spare[key]
            if broken=="seed":
                bad=s.seed_argb_le[:3]+bytes([1])+s.seed_argb_le[4:]
                spare[key]=Slab(bad,s.shaded_argb_le,s.before_d24s8_le,s.after_d24s8_le)
            else:
                bad=b"\x00"+s.after_d24s8_le[1:]
                spare[key]=Slab(s.seed_argb_le,s.shaded_argb_le,s.before_d24s8_le,bad)
            with self.assertRaisesRegex(Guard,"destination seed|preserve D24S8"):
                map_case(1,127,spare)

    def test_independent_reconstructs_remapped_u8_values(self):
        r=map_case(0,254,synthetic(0,254,"permute"))
        self.assertTrue(r["probe_checks_ok"])
        self.assertEqual(r["map"][0],tuple((s+1)%256 for s in range(W)))
        self.assertNotEqual(r["diff_bgra"][0],0)
        self.assertTrue(agree(r,dict(r)))
        with self.assertRaisesRegex(Guard,"disagrees"):
            agree(r,dict(r,diff_bgra=(0,0,0,0)))


class Admission(unittest.TestCase):
    def setUp(self):
        _,self.cases=parse(wire(),sha(wire()))
        self.word=lambda a, b: (a<<24)|b
        self.entry=(7,self.word(1,1))
        self.keys=[[1,1,9,2,16,0],[1,1,9,2,17,0]]
        self.work="f"*64

    def test_missing_measured_and_conservative_are_different_axes(self):
        t=attempt(1,[self.entry,(9,self.word(2,15))],[7],self.cases)
        self.assertEqual(t["first_positively_sampled_entry"]["material_reason"],"measured-rgb-nonfit")
        self.assertEqual(t["rejected_entries"][1]["material_reason"],"unknown-alpha")
        self.assertEqual(t["rejected_entries"][1]["sampling"],"conservative-only")
        self.assertTrue(attempt(1,[self.entry],[],self.cases)["only_conservative_unsampled_blocked"])
        self.assertFalse(attempt(1,[self.entry],None,self.cases)["only_conservative_unsampled_blocked"])
        self.assertEqual(attempt(0,[self.entry],[7],self.cases)
                         ["first_positively_sampled_entry"]["material_reason"],"measured-alpha-mismatch")

    def test_unknown_historical_diagnostic_does_not_guess_owner(self):
        one={"key":self.keys[0],"work_id":self.work,"origin_draws":30,
             "first":{"kind":"unclassified","code":8,"draw":0,"blend":None},"present":None}
        two={"key":self.keys[1],"work_id":None,"origin_draws":None,"first":None,"present":None}
        z=selected(self.keys,[one,two],self.cases)
        self.assertEqual(z["unobserved_commit_count"],2)
        self.assertIsNone(z["rows"][0]["first"]["palette_evidence"])
        self.assertFalse(z["actual_native_proof_verified"])
        with self.assertRaisesRegex(Guard,"omitted"):
            selected(self.keys,[one],self.cases)

    def test_first_resource_rejection_vs_external_cpu_owner(self):
        o={"ordinal":42,"owner":"packed-cpu","key":self.keys[0],"work_id":self.work,"capture_sha256":"1"*64}
        some={"key":self.keys[0],"work_id":self.work,"origin_draws":30,
              "first":{"kind":"queue","code":50,"draw":None,"blend":None},
              "present":{"ordinal":42,"owner":"packed-cpu","external":o}}
        z=selected(self.keys[:1],[some],self.cases)
        self.assertEqual(z["rows"][0]["first"]["kind"],"queue")
        self.assertTrue(z["rows"][0]["independent_owner_bound"])
        self.assertEqual(z["rows"][0]["observed_owner"],"packed-cpu")
        q=deepcopy(some); q["present"]["external"]["ordinal"]=41
        with self.assertRaisesRegex(Guard,"different external"):
            selected(self.keys[:1],[q],self.cases)

    def test_admission_prediction_without_any_actual_blocker_refuses(self):
        row={"key":self.keys[0],"work_id":self.work,"origin_draws":30,
             "first":{"kind":"blend","code":8,"draw":4,
                      "blend":{"mode":1,"effective":[(3,self.word(1,3))],"positively_sampled":[3]}},
             "present":None}
        with self.assertRaisesRegex(Guard,"no model evidence"):
            selected(self.keys[:1],[row],self.cases)
        with self.assertRaisesRegex(Guard,"bad coverage mask"):
            attempt(1,[self.entry],[3,7],self.cases)


if __name__=="__main__":
    unittest.main()
