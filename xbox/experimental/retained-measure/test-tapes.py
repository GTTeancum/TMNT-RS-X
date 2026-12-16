#!/usr/bin/env python3
"""Standalone replay transport/witness and admission tests, synthetic only."""
import csv
import io
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory
import sys

exe=Path(sys.argv[1]).resolve(strict=True)
def run(cwd,*args,rc=0):
    r=subprocess.run([exe,*args], cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE,check=False)
    assert r.returncode==rc,(args,r.returncode,r.stdout,r.stderr)
    return r.stdout.decode()
with TemporaryDirectory(prefix="tmnx-retained-test-")as t:
    d=Path(t)
    run(d,"--synthetic-capture")
    a,b=(d/f"host-tile-{i}.bin" for i in (11,12))
    table={}
    for w,h in ((25,15),(16,16),(100,30),(400,30)):
        rows=list(csv.DictReader(io.StringIO(run(d,"--measure",str(w),str(h),a,b))))
        assert len(rows)==24
        assert {int(r["frame"]) for r in rows}=={1,2}
        assert not any(int(r["scan_pixels"])!=307200 for r in rows) # two cold physical pages, not warm
        assert {int(r["full_packed_pixels"]) for r in rows}=={68373}
        table[w,h]={int(r["tile_packed_pixels"])for r in rows}
    assert table[25,15]==table[16,16]=={0}
    assert table[100,30]=={53100,53280} and table[400,30]=={68373}
    run(d,"--measure","25","15",a,a,rc=4)
    run(d,"--measure","1","1",a,b,rc=2)
    orig=b.read_bytes();z=d/"negative.bin"
    z.write_bytes(orig[:-1]);run(d,"--measure","25","15",a,z,rc=4)
    for depth in (False,True):
        # The final payload is RC_PLANES kind/id + two 400x240x4 planes,
        # RC_VERIFY kind/id/hashes (16B), then RC_DONE kind/fields (16B).
        o=len(orig)-32-2*400*240*4
        assert struct.unpack_from("<II",orig,o-8)==(8,0)
        i=o+int(depth)*400*240*4+37
        corrupt=bytearray(orig)
        corrupt[i]^=0x10
        z.write_bytes(corrupt);run(d,"--measure","25","15",a,z,rc=4)
print("4 exact synthetic tile shapes; unchanged baseline lane verification; 5 distrust controls.")
