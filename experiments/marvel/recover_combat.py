"""Recover a private, owned-copy melee test fixture; never commit its output."""

import ctypes as C, zlib, re, struct
from pathlib import Path
S=C.c_char_p; V=C.c_void_p; I=C.c_int; L=C.c_size_t
lib=C.CDLL('libarchive.so.13')
def sig(n,r,*p):
 f=getattr(lib,n); f.restype=r; f.argtypes=p; return f
def get_many(archive, paths):
 if not Path(archive).is_file(): raise FileNotFoundError(archive)
 out={}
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
   p=name(e)
   path=next((x for x in paths if p.endswith(x)),None)
   if path is None:continue
   n=size(e)
   if not 0<n<=4*1024*1024: raise ValueError('invalid compressed item size')
   b=C.create_string_buffer(n); pos=0
   while pos<n:
    got=ok(read(a,C.byref(b,pos),n-pos))
    if not got:raise EOFError(path)
    pos+=got
   z=zlib.decompressobj(-15); out[path]=z.decompress(b.raw,8*1024*1024)
   if not z.eof or z.unused_data: raise ValueError('invalid raw-deflate item')
   if len(out)==len(paths): return out
  raise FileNotFoundError(set(paths)-out.keys())
 finally: sig('archive_read_free',I,V)(a)


import argparse, json, struct, sys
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

def read_anim(data):
 v=Reader(data)
 v.expect('ParisSerializer.Animator2dDataReadWriter')
 out={}
 def count(limit=4096):
  n=v.u32()
  if n>limit: raise ParseError(f'count {n} at +{v.pos}')
  return n
 def rect():return tuple(v.unpack('<i') for _ in range(4))
 def boxes():
  return [(rect(),v.str()) for _ in range(count())]
 for _ in range(count()):
  cycle=v.flag()
  fs=[]
  for i in range(count()):
   anc=[(v.str(),v.unpack('<f'),v.unpack('<f')) for _ in range(count())]
   att=boxes()
   dt=v.unpack('<f');freezable=v.flag()
   msg=[]
   for _ in range(count()):
    t=v.str();once=v.flag()
    if t=='ParisSerializer.AnimationAudioMessageReadWriter':msg.append(('audio',once,v.str()))
    elif t=='ParisSerializer.AnimationCustomMessageReadWriter':msg.append(('custom',once,v.u32(),v.str()))
    else:raise ParseError(f'unsupported msg {t!r} at +{v.pos}')
   pos=(v.unpack('<f'),v.unpack('<f'))
   atlasrect=rect();texture=v.unpack('<B')
   hurt=boxes()
   fs.append(dict(duration_s=dt,freezable=freezable,anchors=anc,attack_boxes=att,hurt_boxes=hurt,messages=msg,draw_offset=pos,atlas_rect=atlasrect,texture_id=texture))
  freezeloop=v.flag();loop=v.unpack('<i');name=v.str()
  out[name]=dict(cycle_on_last_frame=cycle,freeze_on_allowed_frames=freezeloop,loop_frame=loop,frames=fs)
 base=v.u32()
 pals=[v.str() for _ in range(count())]
 palette_file=v.str()
 textures=[v.str() for _ in range(count())]
 if v.pos!=len(data):raise ParseError(f'{len(data)-v.pos} trailing bytes')
 return out,(base,pals,palette_file,textures)

def first_attack(d):
 m=next(markers(d,'CharacterAttackInfoReadWriter'),None)
 if m is None: raise ParseError('no CharacterAttackInfo in selected asset')
 v=Reader(d[m.end():])
 v.expect('ParisSerializer.AttackIDReadWriter')
 guid=v.str()
 if v.str()!=guid:raise ParseError('attack reference fields disagree')
 return guid

def read_attack(d,uid):
 q=d.index(uid.encode())
 rx=re.compile(rb'ParisSerializer\.(?:PlayerAttackStats|MeleeAttackStats|EnemyAttackStats)ReadWriter')
 matches=list(rx.finditer(d,0,q))
 if not matches: raise ParseError('attack record header not found')
 mt=matches[-1]; v=Reader(d[mt.end():])
 effect=v.u32(); vals=[v.unpack('<f') for _ in range(8)]; props=v.u32()
 v.expect('ParisSerializer.DamageTypeIDReadWriter');typ=(v.str(),v.str())
 depth=(v.unpack('<f'),v.unpack('<f')); edrain=v.u32();hitdir=v.u32()
 if v.str()!=uid:raise ParseError('attack GUID mismatch')
 grab=v.flag();v.expect('ParisSerializer.KnockdownTypeIDReadWriter');kd=(v.str(),v.str())
 multiboss=v.flag();multicount=v.u32();multidt=v.unpack('<f');multinf=v.flag();name=v.str(); reaction=v.u32()
 result=dict(name=name,base_damage=vals[-2],player_damage_override=vals[-1] or None,damage_properties=props,
     damage_type=typ[-1],depth=depth,grab=grab,knockdown=kd[-1],multihit_count=multicount,multihit_delay_s=multidt,
     multihit_infinite=multinf,multihit_boss_only=multiboss,reaction=reaction)
 for which in ('air','air_alt','moving','moving_alt','normal','normal_alt'):
  v.expect('ParisSerializer.AttackAnimationGroupReadWriter')
  anim=[]
  for j in range(3):
   v.expect('ParisSerializer.AnimationIDReadWriter');anim.append(v.str())
  result[which]=dict(loop=anim[0],recovery=anim[1],start=anim[2],duration_s=v.unpack('<f'),repeats=v.u32(),setting=v.u32())
 v.take(4+2+4+2+16+4+4+4+8+2)
 n=v.u32()
 result['projectile_steps']=n
 if not n:
  result['vertical_displacement']=(v.unpack('<f'),v.unpack('<f'))
  if b'PlayerAttackStats' in mt.group():
   result.update(ammo=v.u32(),energy=v.u32(),cancelable=v.flag(),jump_cancel=v.flag())
 return result

def main():
 ap=argparse.ArgumentParser(description='Private recovery fixture; only output into a non-repository directory.')
 ap.add_argument('archive',type=Path)
 opts=ap.parse_args()
 actors=(
   ('spider',b'/Characters/Spiderman.zpbn',b'/Animations/Players/Spiderman/Spiderman.zpbn'),
   ('cap',b'/Characters/CaptainAmerica.zpbn',b'/Animations/Players/CaptainAmerica/CaptainAmerica.zpbn'),
   ('bug',b'/Actor2d/Enemy/BugTrooperMelee.zpbn',b'/Animations/Enemies/Bug/BugRank01.zpbn'),
 )
 table=b'/Attacks/Attacks.zpbn'
 try:
  data=get_many(opts.archive,[table]+[p for _,*paths in actors for p in paths])
  out={}
  for name,attack_file,animation_file in actors:
   stat=read_attack(data[table],first_attack(data[attack_file]))
   if stat['projectile_steps']!=0 or stat['multihit_count'] or stat['multihit_infinite']:
    raise ParseError('attack outside single-hit melee recovery fixture')
   anim,info=read_anim(data[animation_file])
   required=['Idle',stat['normal']['start'],'Hitstun']
   if name in ('spider','cap'):required+=['Walkstart','Walk']
   if name=='cap':required+=['IdleShield','Attack1Shield','WalkstartShield','WalkShield']
   expected=required
   out[name]=dict(attack=stat,atlas=dict(base_texture_count=info[0],palette_names=info[1],palette_file=info[2],
        textures=info[3]),animations={n:anim[n] for n in expected if n in anim})
   if any(n not in out[name]['animations'] for n in required):
    raise ParseError(f'{name}: required clip missing')
  print(json.dumps(out,indent=2))
  return 0
 except (OSError,ValueError,EOFError,struct.error,zlib.error) as e:
  print(f'FAIL: {e}',file=sys.stderr)
  return 1
if __name__=='__main__':sys.exit(main())
