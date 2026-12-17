"""Synthetic clock-, ticket-, and physical generation controls."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from charge import Guard
from commit_join import CAP, SEAL_FIELDS
from phase_join import (HEAD, ROW, DEVICE, NODE, GPU, CPU, PROOF, DISCARDED,
    MAX_HOST, WARM_FLOOR, PROBE_MEMORY_HOLDBACK, phases, read_guest, read_device, match_display)

A=0x300000;B=0x500000;C=0x700000;MARK=0x14000;PUT=0xc400
PLAN=dict(schema='TMNX-active-plan-v1',min_unused=0,minimum_busy=64,maximum_ns=3*10**9,
          retained_window_neighbors=1,native_boundary='post-real-present-qpc')
del PLAN['min_unused']

def source():
    # Each ticket uses the same put endpoint, and owner pages are reused.
    # Runtime IRQ wraps independently of the host device request epoch.
    specs=[(B,20,'normal','gpu',GPU,99,0,0,True),
           (A,0,'normal','cpu-fallback',CPU|DISCARDED,100,0,8192,True),
           (C,0,'normal','cpu',CPU,101,0,0,True),
           (B,21,'normal','gpu',GPU,102,0,0,True),
           (A,22,'normal','gpu',GPU,103,0,0,False),
           (C,23,'parity-readback','gpu',GPU|PROOF,104,2,0,True)]
    rows=[];guest=[];requests=[];swaps=[];puts=[];ends=[]
    prior=100000
    for i,(own,t,ctx,path,flags,pg,arm,up,show) in enumerate(specs):
        commit=prior+10000; present=33+i; h=10000000+i*20000000; epoch=46+i
        requests.append(dict(epoch=epoch,host_ns=h+10000,owner=own))
        if show:
            swaps.append(dict(sequence=3+len(swaps),host_ns=h+12000,
                source='gl-selected' if flags&GPU else 'vga-shared',epoch=epoch,owner=own))
        else:swaps.append(dict(sequence=3+len(swaps),host_ns=h+12000,source='unknown',epoch=None,owner=None))
        q=([prior+x for x in (200,220,800,850,900,6100,6600,9000)] if t else [0]*8)
        stamp=(0xfffffffe+i)&0xffffffff
        guest.append([*q,present,commit,own,stamp,t,t,MARK if t else 0,PUT if t else 0,flags,arm])
        if t:puts.append((h+100,0,PUT));ends.append((h+5000,MARK,t))
        rows.append(dict(present=present,tick=pg,prev=prior,commit=commit,idle=[],discipline=[ctx],
            request=[i+1,own],cohort=['busy',1,22,1,3,34],path=path,original_draws=10,
            gpu_only=10 if flags&GPU else 0,mixed=0,cpu=10 if flags&CPU else 0,discarded=10 if flags&DISCARDED else 0,
            upload_bytes=up,copy_ticks=0,retire_ticks=5200 if t else 0,sample_free_bytes=18<<20))
        prior=commit
    # Final anchor has two actual stable independent swap generations.
    last=swaps[-1].copy();last['sequence']+=1;last['host_ns']+=1;swaps.append(last)
    beg=dict(commit=100000,present=32,base_owner=C,held_at_anchor=True)
    end=dict(commit=prior,present=32+len(rows),base_owner=C,held_at_anchor=True)
    hp=dict(completed=True,dropped=0,capture_kind='display-metadata-only',
            first=dict(host_ns=70,owner=C,epoch=45,serial_barrier=True,stable_swaps=2),
            last=dict(host_ns=990000000,owner=C,epoch=45+len(rows),serial_barrier=True,stable_swaps=2),
            requests=requests,swaps=swaps)
    capture=dict(schema='TMNX-active-window-v1',binding={k:'a'*64 for k in SEAL_FIELDS},
        native=dict(clock_hz=1000000,completed=True,dropped=0,buffered_only=True,begin=beg,end=end,frames=rows),
        external=hp,memory=dict(physical_cap_bytes=CAP,samples=[dict(phase='busy',free_bytes=18<<20)],ledger_exhaustive=False))
    guest_head=(b'TMNPHAS1',len(guest),ROW.size,1000000,32,100000,C,0xfffffffd,19,1,38)
    return capture,guest_head,guest,puts,ends

def guest_bytes(head,rows):
    return HEAD.pack(*head)+b''.join(ROW.pack(*r)for r in rows)

def device_bytes(puts,ends):
    return DEVICE.pack(b'TMNDEV1\0',len(puts),len(ends))+b''.join(NODE.pack(*r)for r in puts+ends)

def check(c,h,r,p,e):
    return phases(c,PLAN,guest_bytes(h,r),device_bytes(p,e),display_bytes(*display_input(c["external"])))

def display_input(ext):
    a=ext['first'];owner=a['owner'];epoch=a['epoch']
    req=[(e,e,owner)for e in range(1,epoch+1)]
    req.extend((item['host_ns'],item['epoch'],item['owner'])for item in ext['requests'])
    sw=[(60,(1<<30)|epoch,owner),(65,(1<<30)|epoch,owner)]
    for s in ext['swaps']:
        j={'gl-selected':1,'vga-shared':2,'unknown':0}[s['source']]
        sw.append((s['host_ns'],(j<<30)|(s['epoch']or 0),s['owner']or 0))
    return req,sw

def display_example():
    c,*_=source();ext=c['external']
    return ext,*display_input(ext)

def display_bytes(a,b):
    return DEVICE.pack(b'TMNDSP1\0',len(a),len(b))+b''.join(NODE.pack(*r) for r in a+b)

class Verify(unittest.TestCase):
    def test_device_display_generation_cross_check(self):
        ext,r,s=display_example()
        self.assertTrue(match_display(ext,display_bytes(r,s)))
    def test_unknown_anchor_not_stable(self):
        ext,r,s=display_example();s[1]=(s[1][0],0,0)
        with self.assertRaisesRegex(Guard,'held anchor lacks two'):match_display(ext,display_bytes(r,s))
    def test_raw_swaps_cannot_omit_unshown_commit(self):
        ext,r,s=display_example();s.pop(4)
        with self.assertRaisesRegex(Guard,'selected display tape'):match_display(ext,display_bytes(r,s))
    def test_cli_requires_verified_monotonic_and_checked_inputs(self):
        c,h,r,p,e=source()
        pl=json.dumps(PLAN).encode()
        c['binding']['preregistered_plan']=hashlib.sha256(pl).hexdigest()
        files={'capture':json.dumps(c).encode(),'plan':pl,'guest':guest_bytes(h,r),'device':device_bytes(p,e),
               'display':display_bytes(*display_input(c['external']))}
        with tempfile.TemporaryDirectory() as tmp:
            args=[sys.executable,'-B',str(Path(__file__).resolve().with_name('phase_join.py'))]
            for k,v in files.items():
                name=Path(tmp)/k;name.write_bytes(v)
                args+=['--'+k,str(name),'--'+k+'-sha',hashlib.sha256(v).hexdigest()]
            for k in ('--device','--display'):
                i=args.index(k)
                one=args[:i]+args[i+4:]+['--same-monotonic-verified']
                no=subprocess.run(one,capture_output=True,check=False)
                self.assertEqual(no.returncode,2)
                self.assertIn(b'both device and display',no.stderr)
            no=subprocess.run(args,capture_output=True,check=False)
            self.assertEqual(no.returncode,2)
            self.assertIn(b'provenance',no.stderr)
            args+=['--same-monotonic-verified']
            yes=subprocess.run(args,capture_output=True,check=True)
            self.assertEqual(json.loads(yes.stdout)['path_counts']['joined_ordinary'],1)
            (Path(tmp)/'guest').write_bytes(files['guest'][:-1])
            no=subprocess.run(args,capture_output=True,check=False)
            self.assertEqual(no.returncode,2)
            self.assertIn(b'hash differs',no.stderr)
    def test_wrong_DMA_channel_not_credit(self):
        c,h,r,p,e=source();p[1]=(p[1][0],13,PUT)
        self.assertIn('missing-or-repeated-exact-put',check(c,h,r,p,e)['same_run_phase_diagnostics'][3]['unknown'])
    def test_exact_and_unknown_selection(self):
        report=check(*source())
        d=report['same_run_phase_diagnostics'];self.assertEqual(len(d),6)
        self.assertEqual(report['path_counts'],dict(gpu_excluded=2,joined_excluded=2,gpu_ordinary=2,
            joined_ordinary=1,unknown_ordinary=1,fallback_retained=1,cpu_retained=1))
        self.assertEqual(d[3]['guest_brackets_qpc']['pack_including_publication_until_observed'],580)
        self.assertEqual(d[3]['device_phases_ns']['put_to_terminal_dispatch'],4900)
        self.assertEqual(d[3]['selection']['host_request_to_swap_ns'],2000)
        self.assertEqual(d[4]['unknown'],['not-independently-shown'])
        self.assertFalse(d[1]['exact_ownership_join'])
        self.assertFalse(report['timing_claim'])
        self.assertIsNone(report['cross_clock_mapping'])
    def test_ambiguous_put_makes_ticket_unknown(self):
        c,h,r,p,e=source();p.insert(2,(p[1][0]+1,0,PUT))
        d=check(c,h,r,p,e)['same_run_phase_diagnostics'][3]
        self.assertIn('missing-or-repeated-exact-put',d['unknown'])
        self.assertIsNone(d['device_phases_ns'])
    def test_same_endpoint_in_a_previous_frame_not_a_match(self):
        c,h,r,p,e=source();p.pop(1)
        self.assertIn('missing-or-repeated-exact-put',check(c,h,r,p,e)['same_run_phase_diagnostics'][3]['unknown'])
    def test_missing_marker_row_unknown(self):
        c,h,r,p,e=source();e.pop(1)
        self.assertIn('missing-or-repeated-exact-terminal',check(c,h,r,p,e)['same_run_phase_diagnostics'][3]['unknown'])
    def test_terminal_wrong_owner_window(self):
        c,h,r,p,e=source()
        e[1]=(50009000,MARK,21)
        self.assertIn('terminal-outside-owner-window',check(c,h,r,p,e)['same_run_phase_diagnostics'][3]['unknown'])
    def test_marker_wrong_address_is_not_the_same_ticket(self):
        c,h,r,p,e=source();e[1]=(e[1][0],0x18000,21)
        self.assertIn('missing-or-repeated-exact-terminal',check(c,h,r,p,e)['same_run_phase_diagnostics'][3]['unknown'])
    def test_duplicate_terminal_blocks_only_ambiguous_ticket(self):
        c,h,r,p,e=source();e.insert(2,(e[1][0]+1,MARK,21))
        d=check(c,h,r,p,e)['same_run_phase_diagnostics']
        self.assertIn('missing-or-repeated-exact-terminal',d[3]['unknown'])
        self.assertTrue(d[0]['exact_ownership_join'])
    def test_unassigned_terminal_drops_ownership_join(self):
        c,h,r,p,e=source();e.insert(2,(e[1][0]+1,MARK,88))
        self.assertIn('unclosed-device-marker-stream',check(c,h,r,p,e)['same_run_phase_diagnostics'][3]['unknown'])
    def test_only_guest_without_device_clock_is_unknown(self):
        c,h,r,*_=source()
        self.assertEqual(phases(c,PLAN,guest_bytes(h,r))['same_run_phase_diagnostics'][3]['unknown'],['no-device-sidecar'])
    def test_device_only_has_no_exact_phase_or_device_credit(self):
        c,h,r,p,e=source()
        d=phases(c,PLAN,guest_bytes(h,r),device_bytes(p,e))['same_run_phase_diagnostics'][3]
        self.assertIn('no-display-sidecar',d['unknown'])
        self.assertFalse(d['exact_ownership_join'])
        self.assertIsNone(d['device_phases_ns'])
        self.assertIsNotNone(d['selection'])  # original observer remains useful
    def test_display_only_has_no_exact_phase_or_device_credit(self):
        c,h,r,_,_=source()
        d=phases(c,PLAN,guest_bytes(h,r),display=display_bytes(*display_input(c['external'])))['same_run_phase_diagnostics'][3]
        self.assertIn('no-device-sidecar',d['unknown'])
        self.assertFalse(d['exact_ownership_join'])
        self.assertIsNone(d['device_phases_ns'])
        self.assertIsNotNone(d['selection'])
    def test_guest_binding_stale_or_other_run(self):
        c,h,r,p,e=source();r[3][9]+=1
        with self.assertRaisesRegex(Guard,'this committed owner'):check(c,h,r,p,e)
    def test_stale_physical_generation_not_relabelled(self):
        c,h,r,p,e=source()
        # Same physical backing, but older generation than a prior successful swap.
        c['external']['swaps'][3]['epoch']=46
        with self.assertRaisesRegex(Guard,'stale, wrong or future'):check(c,h,r,p,e)
    def test_cpu_fallback_not_allowed_to_claim_gl_scanout(self):
        c,h,r,p,e=source();c['external']['swaps'][1]['source']='gl-selected'
        with self.assertRaisesRegex(Guard,'actual selected display path'):check(c,h,r,p,e)
    def test_ambiguous_wrap_and_gap(self):
        c,h,r,p,e=source();r[3][11]=0xffffffff
        with self.assertRaisesRegex(Guard,'nonconsecutive guest phase/owner'):check(c,h,r,p,e)
        c,h,r,p,e=source();r[3][8]+=1
        with self.assertRaisesRegex(Guard,'nonconsecutive guest phase/owner'):check(c,h,r,p,e)
    def test_gpu_marker_backward(self):
        c,h,r,p,e=source();r[3][5]=r[3][4]-1
        with self.assertRaisesRegex(Guard,'backwards or overlapping'):check(c,h,r,p,e)
    def test_ticket_rollover_fails_closed(self):
        c,h,r,p,e=source();h=(*h[:8],0xffffffff,*h[9:])
        with self.assertRaisesRegex(Guard,'phase ticket/marker'):check(c,h,r,p,e)
    def test_marker_leaked_from_previous_owner_not_credit(self):
        c,h,r,p,e=source();e[1]=(e[0][0]+1,MARK,21)
        self.assertIn('terminal-outside-owner-window',check(c,h,r,p,e)['same_run_phase_diagnostics'][3]['unknown'])
    def test_near_floor_and_history_do_not_change_admission(self):
        c,h,r,p,e=source()
        c['native']['frames'][3]['sample_free_bytes']=WARM_FLOOR+PROBE_MEMORY_HOLDBACK
        d=check(c,h,r,p,e)['same_run_phase_diagnostics']
        self.assertEqual(d[3]['memory_comparability'],'incomparable-missing-or-near-sampled-floor')
        self.assertEqual(d[1]['memory_comparability'],'incomparable-fallback-upload-or-proof')
        self.assertTrue(d[3]['exact_ownership_join'])  # provenance, not a comparable sample
    def test_anchored_proof_is_never_a_timed_interval(self):
        c,h,r,p,e=source();c['native']['frames'][-1]['discipline']=['normal']
        with self.assertRaisesRegex(Guard,'untimed proof'):check(c,h,r,p,e)
    def test_truncation_and_count(self):
        c,h,r,p,e=source();g=guest_bytes(h,r)
        for bad in [g[:-1],g+b'\0',g[:8],g[:64]]:
            with self.assertRaises(Guard):read_guest(bad)
        for bad in [device_bytes(p,e)[:-1],DEVICE.pack(b'TMNDEV1\0',0,MAX_HOST+1)]:
            with self.assertRaises(Guard):read_device(bad)
    def test_gpu_proof_not_closed_without_end(self):
        c,h,r,p,e=source();r[-1][-2]=GPU;r[-1][-1]=0
        with self.assertRaisesRegex(Guard,'missing held proof'):check(c,h,r,p,e)
    def test_attempted_fallback_remains_visible_without_invented_backend(self):
        c,h,r,p,e=source()
        r[1][0:8]=[r[0][9]+30,0,0,r[0][9]+140,0,0,0,0]
        r[1][12:16]=[21,0,0,0]
        for row in r[3:]:
            row[12]+=1;row[13]+=1
        e=[e[0],*[(t,o,s+1)for t,o,s in e[1:]]]
        report=check(c,h,r,p,e)
        f=report['same_run_phase_diagnostics'][1]
        self.assertEqual(f['path'],'cpu-fallback')
        self.assertGreater(f['guest_brackets_qpc']['submit_including_pack'],0)
        self.assertIn('unpublished-or-unattributed-attempt',f['unknown'])
        self.assertIsNone(f['device_phases_ns'])

if __name__=='__main__':unittest.main()
