#!/usr/bin/env python3
"""Build the portable synthetic controls. No private paths, archives or guest."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile
here=Path(__file__).resolve().parent
deps=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else here.parent
env={**os.environ,'PYTHONPATH':str(deps),
     'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1','UBSAN_OPTIONS':'halt_on_error=1'}
sys.path.insert(0,str(deps))
from phase_join import read_guest,read_device
with tempfile.TemporaryDirectory(prefix='phase-test-') as t:
    t=Path(t);exe=t/'phase';g=t/'guest.bin';h=t/'device.bin';old=None
    for opt in (['-O2'],['-O1','-g','-fno-omit-frame-pointer','-fsanitize=address,undefined','-fno-sanitize-recover=all']):
        subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-pedantic','-no-pie',*opt,
                        str(here/'test_phase_clock.c'),'-o',str(exe)],check=True,env=env)
        subprocess.run([str(exe),str(g),str(h)],check=True,env=env)
        data=g.read_bytes(),h.read_bytes()
        if old:assert old==data
        old=data
        hz,first,rows=read_guest(data[0]);p,e=read_device(data[1])
        assert hz==1000000 and first['arm']==1 and rows[-1]['arm']==2
        assert len(rows)==3 and len(p)==len(e)==2
subprocess.run([sys.executable,'-B',str(here/'test_phase_join.py')],check=True,env=env)
