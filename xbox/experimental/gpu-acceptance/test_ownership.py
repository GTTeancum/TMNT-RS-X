"""Adversarial host-only ownership checks; no console or external files."""
import unittest
from copy import deepcopy

from charge import Guard
from ownership import PAGES, PAGE, audit


def rows(*items):
    return [dict(seq=i, op=op, **fields) for i, (op, fields) in enumerate(items, 1)]


class Ledger(unittest.TestCase):
    def setUp(self):
        self.phases = ["loading", "combat", "fallback", "return", "combat"]
        self.r = rows(
            ("phase", dict(name="loading")),
            ("allocate", dict(id=1, bucket="scanout", pages=300, requested=1228800)),
            ("allocate", dict(id=2, bucket="gpu-color", pages=300, requested=1228800)),
            ("allocate", dict(id=3, bucket="upload", pages=120, requested=400000)),
            ("allocate", dict(id=4, bucket="gpu-texture", pages=600, requested=2400000)),
            ("alias", dict(id=5, backing=4)),
            ("present", dict(ordinal=1, scanout=1)),
            ("pages", dict(available=3680)),
            ("phase", dict(name="combat")),
            ("submit", dict(fence=1, objects=[2, 3, 4, 5])),
            ("unalias", dict(id=5)),
            ("retire", dict(fence=1)),
            ("free", dict(id=3)),
            ("present", dict(ordinal=2, scanout=2)),
            ("pages", dict(available=3800)),
            ("phase", dict(name="fallback")),
            ("allocate", dict(id=6, bucket="cpu-fallback", pages=600, requested=2400000)),
            ("present", dict(ordinal=3, scanout=1)),
            ("free", dict(id=2)),
            ("free", dict(id=6)),
            ("pages", dict(available=4100)),
            ("phase", dict(name="return")),
            ("free", dict(id=4)),
            ("pages", dict(available=4700)),
            ("phase", dict(name="combat")),
            ("allocate", dict(id=7, bucket="gpu-texture", pages=600, requested=2400000)),
            ("pages", dict(available=4100)))

    def go(self, r=None, phases=None, seed=5000, blank=True):
        return audit(seed, self.r if r is None else r,
                     self.phases if phases is None else phases, blank_origin=blank)

    def replace(self, row, **kw):
        r = deepcopy(self.r)
        r[row - 1] = dict(seq=row, **kw)
        return r

    def test_all_loaded_owners_and_transients(self):
        z = self.go()
        self.assertEqual(z["derived_peak_bytes"], (PAGES - 3200) * PAGE)
        self.assertEqual(z["last_scanout"], 1)
        self.assertEqual([x["phase"] for x in z["phase_reports"]], self.phases)
        self.assertEqual(z["phase_reports"][0]["peak_live_classes"]["upload"], 120)
        self.assertEqual(z["phase_reports"][2]["peak_live_classes"]["cpu-fallback"], 600)
        self.assertTrue(z["physical_samples_reconciled"])
        self.assertFalse(z["native_allocator_coverage_verified"])

    def test_presentation_requires_last_frame_release_not_only_fence(self):
        with self.assertRaisesRegex(Guard, "physical scanout"):
            self.go(self.replace(18, op="free", id=2))

    def test_reject_present_before_gpu_fence(self):
        with self.assertRaisesRegex(Guard, "writes are retired"):
            self.go(self.replace(12, op="present", ordinal=2, scanout=2))

    def test_reject_free_upload_during_pending_gpu(self):
        with self.assertRaisesRegex(Guard, "still in GPU use"):
            self.go(self.replace(12, op="free", id=3))

    def test_alias_no_double_charge_but_pins_its_owner(self):
        with self.assertRaisesRegex(Guard, "still has live views"):
            self.go(self.replace(10, op="free", id=4))
        self.assertEqual(self.go()["remaining_physically_owned_pages_by_family"],
                         {"scanout": 300, "gpu-texture": 600})

    def test_cross_frame_retirement_releases_only_earlier_fences(self):
        r = rows(
            ("phase", dict(name="reuse")),
            ("allocate", dict(id=1, bucket="gpu-palette", pages=1, requested=64)),
            ("submit", dict(fence=1, objects=[1])),
            ("submit", dict(fence=2, objects=[1])),
            ("retire", dict(fence=1)),
            ("free", dict(id=1)),
            ("pages", dict(available=5000)))
        with self.assertRaisesRegex(Guard, "still in GPU use"):
            self.go(r, ["reuse"])
        r[4]["fence"] = 2
        self.assertTrue(self.go(r, ["reuse"])["physical_samples_reconciled"])

    def test_cap_detects_earlier_overlap_not_only_end_snapshots(self):
        with self.assertRaisesRegex(Guard, "physical overlap exceeded"):
            self.go(seed=1350)

    def test_detect_unknown_or_uncharged_pool(self):
        r = deepcopy(self.r)
        r[7]["available"] += 2
        z = self.go(r)
        self.assertFalse(z["physical_samples_reconciled"])
        self.assertEqual(z["inconsistent_page_samples"], [
            {"seq": 8, "observed_available_pages": 3682,
             "derived_available_pages": 3680}])

    def test_loss_of_event_or_phase_cannot_be_censored(self):
        with self.assertRaisesRegex(Guard, "missing or duplicated"):
            self.go(self.r[:4] + self.r[5:])
        with self.assertRaisesRegex(Guard, "lifecycle phase missing"):
            self.go(self.r[:24])
        with self.assertRaisesRegex(Guard, "end reconciliation"):
            self.go(self.r[:-1])

    def test_detect_pack_reuse_or_bad_metadata(self):
        with self.assertRaisesRegex(Guard, "duplicate live handle"):
            self.go(self.replace(17, op="allocate", id=4, bucket="heap", pages=5, requested=120))
        with self.assertRaisesRegex(Guard, "unclassified physical allocation"):
            self.go(self.replace(17, op="allocate", id=6, bucket="unknown", pages=5, requested=120))
        with self.assertRaisesRegex(Guard, "confirmed|missing blank"):
            self.go(blank=False)
        with self.assertRaisesRegex(Guard, "physical presentation"):
            self.go(self.replace(18, op="present", ordinal=4, scanout=1))

    def test_failed_request_is_visible_not_bytes_released(self):
        r = self.replace(26, op="fail", bucket="gpu-texture", requested=2400000)
        r[26]["available"] = 4700
        z = self.go(r)
        self.assertTrue(z["physical_samples_reconciled"])
        self.assertEqual(z["failed_allocations"], [{"seq": 26, "phase": 5,
                                                   "bucket": "gpu-texture", "requested": 2400000}])

    def test_handle_reuse_is_not_same_logged_generation(self):
        with self.assertRaisesRegex(Guard, "old handle generation"):
            self.go(self.replace(26, op="allocate", id=4, bucket="gpu-texture",
                                 pages=600, requested=2400000))


if __name__ == "__main__":
    unittest.main()
