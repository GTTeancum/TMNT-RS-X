"""Synthetic sealed transport controls, no emulator/game assets."""
from hashlib import sha256
from pathlib import Path
import struct
from tempfile import TemporaryDirectory
import unittest

from readback import NATIVE, TAP, take, bind_files


def w(prefix, body):
    return prefix+body.encode("utf-8")+b"\n"


one = dict(role=1, count=2, stage=1, gate=5, wave=2, minEnemies=2,
           maxEnemies=5, stable=2, minimumCameraStep=0, requires=[])
two = dict(role=2, count=1, stage=1, gate=-1, wave=-1, minEnemies=0,
           maxEnemies=3, stable=2, minimumCameraStep=0, requires=[1])


def serial():
    return b"".join((
      w(TAP,"armed|role=1|stage=1|gate=5|wave=2|frame=70|present=200"),
      w(NATIVE,"closed|role=1|part=1|frame=360|ok=1|draws=14|textures=7|bytes=768028"),
      w(TAP,"observed|role=1|part=1|stamp=1|render=360|stage=1|gate=5|wave=2|frame=71|present=201|gpu=0|live=1|enemies=4|hp=3|cam=900|hold_ms=0"),
      w(NATIVE,"closed|role=1|part=2|frame=361|ok=1|draws=16|textures=2|bytes=768028"),
      w(TAP,"observed|role=1|part=2|stamp=2|render=361|stage=1|gate=5|wave=2|frame=72|present=202|gpu=0|live=1|enemies=4|hp=3|cam=900|hold_ms=1200"),
      w(TAP,"end|role=1|part=2|stamp=2|present=202"),
      b"a different serial record may be in between\n",
      w(TAP,"armed|role=2|stage=1|gate=-1|wave=-1|frame=320|present=540"),
      w(NATIVE,"closed|role=2|part=1|frame=811|ok=1|draws=10|textures=4|bytes=768028"),
      w(TAP,"observed|role=2|part=1|stamp=3|render=811|stage=1|gate=-1|wave=-1|frame=321|present=541|gpu=1|live=1|enemies=0|hp=3|cam=740|hold_ms=0"),
    ))


class Evidence(unittest.TestCase):
    def run_parser(self, raw, plan=None):
        return take(raw,[one,two] if plan is None else plan,sha256(raw).hexdigest())

    def test_complete_two_roles_have_only_native_commit_claims(self):
        r=self.run_parser(serial())
        self.assertEqual(r["completed"],[1,2])
        self.assertEqual(r["missing"],[])
        p=r["roles"][1]["parts"][-1]
        self.assertTrue(p["untimed_aperture_closed"])
        self.assertEqual(p["scene_commit"]["present"],202)
        self.assertFalse(p["external_optical_bound"])
        self.assertFalse(r["timing_valid"])

    def test_does_not_remap_native_id(self):
        for old,new,msg in (
            (b"stamp=2|render=361",b"stamp=1|render=361","just-closed"),
            (b"render=361|stage=1",b"render=369|stage=1","just-closed"),
            (b"frame=72|present=202",b"frame=72|present=203","missed a native"),
            (b"stage=1|gate=5|wave=2|frame=72",b"stage=1|gate=6|wave=2|frame=72","left the specified"),
            (b"part=2|frame=361|ok=1",b"part=2|frame=361|ok=0","failed capture"),
            (b"end|role=1|part=2|stamp=2",b"end|role=1|part=1|stamp=2","foreign optical"),
        ):
            with self.assertRaisesRegex(ValueError,msg):
                self.run_parser(serial().replace(old,new,1))

    def test_truncated_or_missing_never_counts_as_all_roles(self):
        start=serial().find(TAP+b"armed|role=2")
        self.assertNotEqual(start,-1)
        prior=self.run_parser(serial()[:start])
        self.assertEqual(prior["missing"],[2])
        with self.assertRaisesRegex(ValueError,"incomplete proof"):
            self.run_parser(serial()[:-1])
        unclosed=serial().split(TAP+b"end")[0]
        with self.assertRaisesRegex(ValueError,"left unclosed"):
            self.run_parser(unclosed)

    def test_hash_and_binary_transport_size_version_footer(self):
        with self.assertRaisesRegex(ValueError,"closed serial from acquisition"):
            take(serial(),[one,two],"a"*64)
        r=self.run_parser(serial())
        with TemporaryDirectory() as t:
            root=Path(t)
            for role,c in r["roles"].items():
                for p in c["parts"]:
                    q=p["native_close"]
                    f=root/f"tmnt-tile-{role}{q['part']}.bin"
                    f.write_bytes(struct.pack("<3I",0x31524354,2,q["frame"])+bytes(768000)+
                                  struct.pack("<4I",6,q["draws"],q["textures"],1))
            bind_files(r,root)
            self.assertIn("raw_tcr2_sha256",r["roles"][2]["parts"][0])
            self.assertFalse(r["have_independent_physical_pixels"])
            f=root/"tmnt-tile-11.bin"
            d=f.read_bytes()
            f.write_bytes(d[:-4]+bytes(4))
            with self.assertRaisesRegex(ValueError,"bad final native stream trailer"):
                bind_files(r,root)

    def test_reject_fake_camera_motion(self):
        moved=dict(one,minimumCameraStep=1)
        with self.assertRaisesRegex(ValueError,"camera movement absent"):
            self.run_parser(serial(),[moved,two])

    def test_no_role_looks_complete_only_in_absent_report(self):
        r=self.run_parser(b"launch log only\n")
        self.assertEqual((r["completed"],r["missing"]),([],[1,2]))

if __name__=="__main__":
    unittest.main()
