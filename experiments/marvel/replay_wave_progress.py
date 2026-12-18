"""Controlled first New York KO-to-next-wave replay, not a camera launch."""
import argparse
import ctypes as C
from pathlib import Path
import sys

from replay_new_york import camera_blocks, get, WaveRule
from replay_ground_walk import SCENE


class Wave(C.Structure):
    _fields_=[("admit",WaveRule),("threshold",C.c_int),("delay",C.c_float)]


class Member(C.Structure):
    _fields_=[(k,C.c_bool) for k in ("wave_object","active","can_block_when_inactive","blocks")]


def run(a):
    blocks=dict(camera_blocks(get(a.archive,SCENE)))
    records=blocks["Camblock_Intro"]
    first=records[4]
    if (first.mask,first.delay,first.threshold,first.start_active)!=(1,2.5,0,False) or records[5].mask!=6:
        raise ValueError("opening authored row did not match")
    lib=C.CDLL(str(a.library.resolve()))
    transfer=lib.marvel_normal_wave_tick
    transfer.argtypes=[C.POINTER(Wave),C.c_size_t,C.c_size_t,C.c_int,C.POINTER(C.c_float),
                       C.c_float]+[C.c_bool]*4+[C.POINTER(Member),C.c_size_t,C.POINTER(C.c_size_t)]
    transfer.restype=C.c_int
    blocks_wave=lib.marvel_enemy_blocks_wave
    blocks_wave.argtypes=[C.c_bool,C.c_bool]
    blocks_wave.restype=C.c_bool
    rows=(Wave*len(records))(*(Wave(WaveRule(r.mask,r.start_active,r.start_active and not r.mask&1),
                                   r.threshold,r.delay) for r in records))
    actor=Member(True,True,False,True)
    timer=C.c_float(first.delay)
    nx=C.c_size_t()
    def step(current,owns=True,delta=.25):
        ret=transfer(rows,len(rows),current,1,C.byref(timer),delta,True,False,owns,False,
                     C.byref(actor),1,C.byref(nx))
        return ret,nx.value
    if step(4)!=(0,4):
        raise ValueError("live active blocker moved early")
    actor.blocks=blocks_wave(False,False)
    if step(4,owns=False)!=(0,4):
        raise ValueError("wrong camera advanced the block")
    if step(4)!=(1,6+int(a.inject_mismatch)) or timer.value<=0:
        raise ValueError("expected opening KO to select row 6 before timeout")
    actor.blocks=True
    timer.value=.25
    if step(4)!=(1,6) or timer.value!=0:
        raise ValueError("ordinary timeout failed with a live blocker")
    actor.blocks=False
    for index,want in [(6,8),(8,12),(12,13)]:
        timer.value=records[index].delay
        if step(index)!=(1,want):
            raise ValueError("later solo cursor does not match the authored order")
    actor.blocks=blocks_wave(False,True)
    actor.active=False
    actor.can_block_when_inactive=True
    timer.value=0
    if step(13)!=(0,13):
        raise ValueError("last wave released despite a blocking spawner")
    actor.blocks=blocks_wave(False,False)
    if step(13)!=(2,len(rows)):
        raise ValueError("last authored row did not exhaust the sequence")
    print("PASS: opening solo KO skips row 5, selects 6 before timeout, then 8/12/13; final exhaustion only after the blocker clears.")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive",type=Path)
    p.add_argument("library",type=Path)
    p.add_argument("--inject-mismatch",action="store_true")
    try:
        run(p.parse_args())
    except (OSError,ValueError,EOFError,KeyError,IndexError) as e:
        print(f"FAIL: {e}",file=sys.stderr)
        return 1
    return 0


if __name__=="__main__":
    sys.exit(main())
