"""Offline New York normal-wave recovery check. No game files are written.

Requires Python 3 and libarchive.so.13 (Linux). Build the adjacent C selector:
  cc -std=c99 -shared -fPIC wave_rules.c -o /tmp/libwave_rules.so
Then run this script with your own 7z archive and that library.
The comparison exercises C authority reset, not intro execution or spawn timing.
"""

import ctypes as C, zlib, re, struct
from pathlib import Path
S=C.c_char_p; V=C.c_void_p; I=C.c_int; L=C.c_size_t
lib=C.CDLL('libarchive.so.13')
def sig(n,r,*p):
 f=getattr(lib,n); f.restype=r; f.argtypes=p; return f
def get(archive, path):
 if not Path(archive).is_file(): raise FileNotFoundError(archive)
 a=sig('archive_read_new',V)()
 sig('archive_read_support_filter_all',I,V)(a)
 sig('archive_read_support_format_7zip',I,V)(a)
 err=sig('archive_error_string',S,V)
 def ok(i):
  if i<0: raise OSError(err(a))
  return i
 ok(sig('archive_read_open_filename',I,V,S,L)(a,str(archive).encode(),1<<18))
 header=sig('archive_read_next_header',I,V,C.POINTER(V))
 name=sig('archive_entry_pathname',S,V)
 size=sig('archive_entry_size',C.c_int64,V)
 read=sig('archive_read_data',C.c_ssize_t,V,V,L)
 e=V()
 try:
  while ok(header(a,C.byref(e)))!=1:
   if not name(e).endswith(path):continue
   n=size(e)
   if not 0<n<=4*1024*1024: raise ValueError('invalid compressed fixture size')
   b=C.create_string_buffer(n); pos=0
   while pos<n:
    got=ok(read(a,C.byref(b,pos),n-pos))
    if not got:raise EOFError(path)
    pos+=got
   z=zlib.decompressobj(-15)
   out=z.decompress(b.raw,8*1024*1024)
   if not z.eof or z.unused_data: raise ValueError('invalid raw-deflate fixture')
   return out
  raise FileNotFoundError(path)
 finally: sig('archive_read_free',I,V)(a)
import argparse, math, sys
from typing import NamedTuple
class Record(NamedTuple):
 mask: int
 delay: float
 threshold: int
 group: str
 start_active: bool
class ParseError(ValueError):
 pass
PREFIX=b'ParisSerializer.'
class Reader:
 def __init__(self, data): self.data=memoryview(data); self.pos=0
 def take(self,n):
  if n<0 or n>len(self.data)-self.pos: raise ParseError(f'truncated field at +{self.pos}')
  i=self.pos; self.pos+=n; return self.data[i:self.pos]
 def unpack(self,fmt): return struct.unpack(fmt,self.take(struct.calcsize(fmt)))[0]
 def u32(self): return self.unpack('<I')
 def flag(self):
  b=self.unpack('<B')
  if b>1:raise ParseError(f'invalid boolean at +{self.pos-1}')
  return bool(b)
 def str(self):
  n=0
  for i in range(5):
   x=self.unpack('<B')
   if i==4 and x>7:raise ParseError('invalid string length')
   n|=(x&127)<<(7*i)
   if not x&128:return bytes(self.take(n)).decode('utf-8')
  raise ParseError('unterminated string length')
 def expect(self, value):
  actual=self.str()
  if actual!=value:raise ParseError(f'expected {value}, got {actual!r} at +{self.pos}')
def markers(buf, name):
 tag=PREFIX+name.encode()
 return re.finditer(re.escape(bytes((len(tag),))+tag),buf)
def camera_blocks(data):
 for mark in markers(data,'CameraBlockTriggerReadWriter'):
  p=mark.end()
  end=p+struct.unpack_from('<I',data,p)[0]
  if not p+4<=end<=len(data):raise ParseError('invalid camera object length')
  v=Reader(data[p+4:end])
  _=v.str()
  if v.u32()!=0:raise ParseError('camera object has children; this scene reader cannot skip them')
  _guid=v.str(); name=v.str()
  v.take(12)
  v.expect('ParisSerializer.RenderPriorityIDReadWriter'); v.str()
  v.flag()
  v.str()
  v.take(4)
  end_blocks=v.u32()
  if end_blocks>128:raise ParseError(f'{name}: implausible end-of-block list size')
  for i in range(end_blocks):
   v.expect('ParisSerializer.EndBlockInfoReadWriter')
   v.expect('ParisSerializer.GroupIDReadWriter')
   v.str();v.flag()
  v.flag()
  v.take(16)
  v.flag()
  v.take(12)
  v.flag()
  v.take(16)
  n=v.u32()
  if n>4096:raise ParseError(f'{name}: implausible wave list size')
  out=[]
  for i in range(n):
   v.expect('ParisSerializer.WaveInfoReadWriter')
   mask=v.u32(); delay=v.unpack('<f'); threshold=v.unpack('<i')
   if mask&~7 or not math.isfinite(delay):raise ParseError(f'{name}: invalid wave properties')
   v.expect('ParisSerializer.GroupIDReadWriter')
   out.append(Record(mask,delay,threshold,v.str(),v.flag()))
  if v.pos!=len(v.data):raise ParseError(f'{name}: unparsed bytes in camera payload')
  yield name,out
from collections import Counter
from itertools import product

class WaveRule(C.Structure):
 _fields_=[('available_tiers',C.c_uint32),('start_active',C.c_bool),('disabled',C.c_bool)]

def compare(blocks, library, inject_mismatch=False):
 def oracle(waves, tier, mode):
  result=[]
  for i,w in enumerate(waves):
   if mode=='after-authoritative-reset':
    disabled=w.start_active and (w.mask&tier)==0
   else:
    disabled=False
   if disabled: continue
   if w.start_active or (w.mask&tier)!=0:
    result.append(i)
  return result
 native=C.CDLL(str(Path(library).resolve()))
 tierfn=native.marvel_wave_tier
 tierfn.argtypes=[C.c_uint,C.c_uint,C.c_bool,C.c_int]; tierfn.restype=C.c_int
 find=native.marvel_find_wave
 find.argtypes=[C.POINTER(WaveRule),C.c_size_t,C.c_size_t,C.c_int]
 find.restype=C.c_size_t
 reset=native.marvel_reset_wave_rules
 reset.argtypes=[C.POINTER(WaveRule),C.c_size_t,C.c_int,C.c_bool]
 reset.restype=None
 counts=Counter(); checks=0
 for (block,waves),(seats,tier),mode in product(blocks,[(1,1),(2,2),(3,2),(4,4)],('raw-selector','after-authoritative-reset')):
  n=len(waves)
  if tierfn(seats,4,False,0)!=tier: raise ParseError(f'{seats} seats: native tier resolution mismatch')
  arr=(WaveRule*n)(*(WaveRule(w.mask,w.start_active,False) for w in waves))
  if mode=='after-authoritative-reset':
   reset(arr,n,tier,True)
  expected=oracle(waves,tier,mode)
  if inject_mismatch:
   expected=[n]+expected
   inject_mismatch=False
  actual=[]
  pos=0
  while pos<n:
   choice=find(arr,n,pos,tier)
   if choice==n: break
   if not pos<=choice<n:raise ParseError(f'{block}: invalid selector index {choice}; search from {pos}')
   actual.append(choice)
   pos=choice+1
  if actual!=expected:
   raise ParseError(f'{block}, {seats} seats, {mode}: wanted {expected}, C returned {actual}')
  checks+=1
  counts[seats,mode]+=len(actual)
  for start in range(n+2):
   want=next((idx for idx in expected if idx>=start),n)
   got=find(arr,n,start,tier)
   if want!=got:
    raise ParseError(f'{block}, {seats} seats, {mode} from {start}: expected {want}, got {got}')
   checks+=1
 return counts,checks

def main():
 p=argparse.ArgumentParser(description='Check normal-wave selection against authored New York records; no retail game execution.')
 p.add_argument('archive',type=Path)
 p.add_argument('library',type=Path)
 p.add_argument('--inject-mismatch',action='store_true',help='Damage expected sequence to test top-level exit status.')
 opts=p.parse_args()
 try:
  data=get(opts.archive,b'/Level/Scene2d/Level01/Level01.zpbn')
  blocks=list(camera_blocks(data))
  n=sum(len(waves) for _,waves in blocks)
  masks=Counter(w.mask for _,waves in blocks for w in waves)
  tagged=sum(1 for _ in markers(data,'WaveInfoReadWriter'))
  if len(blocks)!=16 or n!=175 or tagged!=n or masks!={1:12,4:2,6:52,7:109}:
   raise ParseError(f'fixture shape mismatch: {len(blocks)} camera blocks, {n}/{tagged} waves, mask counts {masks}')
  names=[name for name,_ in blocks]
  if len(names)!=len(set(names)): raise ParseError('duplicate camera block name')
  counts,checks=compare(blocks,opts.library,opts.inject_mismatch)
 except (OSError,ValueError,EOFError,zlib.error,struct.error) as e:
  print(f'FAIL: {e}',file=sys.stderr)
  return 1
 print(f'PASS: {len(blocks)} authored blocks, {n} records, {checks} native comparisons.')
 for seats in range(1,5):
  print(f'{seats} seats: raw selector {counts[seats,"raw-selector"]}; after authoritative reset {counts[seats,"after-authoritative-reset"]}')
 return 0

if __name__=='__main__':
 sys.exit(main())

