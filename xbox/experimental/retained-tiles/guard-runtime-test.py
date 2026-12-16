#!/usr/bin/env python3
"""Exercise the actual private recorder compiled with host-only faults."""
from pathlib import Path
import os,re,subprocess,sys,tempfile

def main():
 exe=Path(sys.argv[1]).resolve(strict=True)
 runs={"none":None,"unknown":1,"disk":2,"exists":3,"write":6,"close":8}
 with tempfile.TemporaryDirectory(prefix="tcr2-sink-test-") as t:
    for fault,reason in runs.items():
        p=Path(t)/fault;p.mkdir()
        if fault=="exists":(p/"host-tile-11.bin").write_bytes(b"untouchable")
        env=dict(os.environ)
        env.pop("TMN_CAPTURE_FAULT",None)
        if reason is not None:env["TMN_CAPTURE_FAULT"]=fault
        r=subprocess.run([exe,"--synthetic-capture"],cwd=p,env=env,capture_output=True,text=True)
        assert r.returncode==0,(fault,r.returncode,r.stderr)
        if reason is None:
            assert r.stderr.count("|ok=1|")==2
            for i in (11,12):subprocess.run([exe,p/f"host-tile-{i}.bin","1"],check=True,capture_output=True)
        else:
            assert "ok=1" not in r.stderr and not (p/"host-tile-12.bin").exists(),(fault,r.stderr)
            assert re.search(r"\|reason="+str(reason)+r"\|",r.stderr),(fault,r.stderr)
            if fault=="exists":assert (p/"host-tile-11.bin").read_bytes()==b"untouchable"
            if fault in ("unknown","disk"):assert not (p/"host-tile-11.bin").exists()
    p=Path(t)/"subpixel";p.mkdir()
    env=dict(os.environ,TMN_CAPTURE_SUBPIX="1");env.pop("TMN_CAPTURE_FAULT",None)
    subprocess.run([exe,"--synthetic-capture"],cwd=p,env=env,check=True,capture_output=True)
    for i in (11,12):
        for w,h in ((25,15),(16,16),(100,30),(400,30)):
            subprocess.run([exe,"--band",p/f"host-tile-{i}.bin",str(w),str(h)],check=True)
 print("Synthetic actual recorder passes orderly success and all named fault paths; packed clipped sample ties also exact")
if __name__=="__main__":main()
