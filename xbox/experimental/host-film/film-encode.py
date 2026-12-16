#!/usr/bin/env python3
"""Encode real submitted SDL frames and exact corresponding app PCM; no invented media."""
from bisect import bisect_right
from pathlib import Path as P
import argparse, array, dataclasses, hashlib, json, re, struct, subprocess as s, wave
H=struct.Struct('<4sIIIQQ')
RATE=48000;FRAME=400*240*4
@dataclasses.dataclass(frozen=True)
class Record:
 t:int
 n:int
 off:int
 size:int

def scan(path,typ,xx,yy,maximum):
 if path.is_symlink() or not path.is_file():raise ValueError(('not an owned record stream',path))
 records=[]; size=path.stat().st_size
 with path.open('rb')as f:
  while f.tell()<size:
   h=f.read(H.size); assert len(h)==H.size
   tag,x,y,n,ts,l=H.unpack(h)
   assert (tag,x,y,n)==(typ,xx,yy,len(records))
   assert ts>0 and (not records or ts>records[-1].t)
   assert 0<l<=maximum and f.tell()+l<=size and (l==FRAME if typ==b'TMV1' else l%4==0)
   records.append(Record(ts,n,f.tell(),l));f.seek(l,1)
 assert records;return records

def read(path):
 return path.read_text(encoding='ascii').strip().splitlines()
def dec(cmd):return s.check_output(['ffmpeg','-nostdin','-v','error',*map(str,cmd)])
def digest(path):
 with path.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def exact(pcm,record):
 with pcm.open('rb')as f:
  for a in record:
   f.seek(a.off);data=f.read(a.size);assert len(data)==a.size;yield data

def encode(args):
 d=args.run.resolve(strict=True);v=d/'film-screen.rgbaq';a=d/'film-sdl.s16q'
 close=read(d/'film-close.tsv');assert len(close)==1
 tag,vn,an,err,vb,ab,ok=close[0].split('\t')
 assert tag=='TMFILM-CLOSED-1' and ok=='1' and err=='0'
 assert (d/'film-events.tsv').is_file()
 vrec=scan(v,b'TMV1',400,240,FRAME);arec=scan(a,b'TMA1',48000,2,16384)
 assert int(vn)==len(vrec) and int(an)==len(arec)
 assert int(vb)==sum(z.size for z in vrec) and int(ab)==sum(z.size for z in arec)
 marks=[]; pause=[]; hold=None; fmt=[]; event_stops=[]
 for row in read(d/'film-events.tsv'):
  t,*values=row.split('\t'); ns=int(values[0])
  if t=='hold':
   assert hold is None;hold=ns
  elif t=='resume':
   assert hold is not None and ns>hold;pause.append((hold,ns));hold=None
  elif t=='close':
   event_stops.append(ns)
   if hold is not None:assert ns>hold;pause.append((hold,ns));hold=None
  elif t=='audio_format':
   fmt.append(tuple(map(int,values[1:])))
  elif t=='context':
   marks.append((ns,*map(int,values[1:])))
  else:assert t=='open'
 assert hold is None and len(event_stops)==1 and len(fmt)==1 and fmt[0][:3]==(48000,2,32784)
 assert all(pause[i-1][1]<=z[0] for i,z in enumerate(pause)if i)
 starts=[r.t for r in arec];prefix=[0]
 for s0 in arec:prefix.append(prefix[-1]+s0.size//4)
 assert len(prefix)>5
 def ai(ns):
  i=bisect_right(starts,ns)-1
  if i<0:return 0
  if i==len(starts)-1:
   rel= min(arec[i].size//4,max(0,round((ns-starts[i])*RATE/1e9)))
  else:
   rel=round((ns-starts[i])/(starts[i+1]-starts[i])*(prefix[i+1]-prefix[i]))
  return prefix[i]+rel
 def on_hold(t):return any(x<=t<y for x,y in pause)
 assert sum(on_hold(r.t) for r in vrec)<=2, "app submitted active frames during a declared long hold"
 title=[m for m in marks if m[1]==1]
 menu=[m for m in marks if m[1]==3]
 busy=[m for m in marks if m[1]==2 and m[2]==1 and m[3]>=0 and m[5] and m[6]>=2 and m[7]>0]
 if args.kind=='game':
  assert title and menu and busy and title[0][0]<menu[0][0]<busy[0][0], "require genuine original title, main menu, then live E1 encounter"
  start=max(starts[0],title[0][0]-50_000_000)
 else:
  start=max(starts[0],vrec[0].t)
 end=min(vrec[-1].t,starts[-1]+arec[-1].size*1_000_000_000//(RATE*4))
 # Keep each timestamped true submitted frame. A hold cut removes exactly
 # the same source sample interval in audio and video, not separate edits.
 chosen=[r for r in vrec if start<=r.t<=end and not on_hold(r.t)]
 assert len(chosen)>40
 lo=ai(chosen[0].t);hi=ai(chosen[-1].t)
 exc=[(max(lo,ai(x)),min(hi,ai(y)))for x,y in pause if x<end and y>start]
 exc=[(x,y)for x,y in exc if x<y]
 assert hi>lo and all(exc[i-1][1]<=x for i,(x,y)in enumerate(exc)if i)
 windows=[];q=lo
 for x,y in exc:
  if q<x:windows.append((q,x))
  q=y
 if q<hi:windows.append((q,hi))
 duration=sum(y-x for x,y in windows)/RATE
 if args.kind=='game':
  assert duration>=90.0,duration
  assert any(start<m[0]<end and not on_hold(m[0])for m in busy)
  assert start<menu[0][0]<end and not on_hold(menu[0][0]), "authentic menu missing after crop"
 else:assert 2.1<duration<4.0
 def media(ns):
  val=ai(ns)
  return val-lo-sum(max(0,min(val,y)-x)for x,y in exc)
 if args.kind=='game':
  assert duration-media(busy[0][0])/RATE>6, "only a moment of real active footage after the first busy exposure"
 pts=[media(r.t)for r in chosen]
 assert pts[0]==0 and all(y>x for x,y in zip(pts,pts[1:]))
 out=args.work.resolve()
 if out.exists() or out.parent!=d:raise ValueError('fresh direct child output only')
 out.mkdir(mode=0o700);frames=out/'frames';frames.mkdir(mode=0o700)
 pcm=b''.join(exact(a,arec))
 assert len(pcm)==4*prefix[-1]
 w=out/'sound-from-callback.wav'; cut=b''.join(pcm[x*4:y*4]for x,y in windows)
 assert len(cut)==round(duration*RATE)*4
 with wave.open(str(w),'wb')as ff:
  ff.setnchannels(2);ff.setsampwidth(2);ff.setframerate(RATE);ff.writeframes(cut)
 del pcm
 concat=out/'original.ffconcat'
 with concat.open('x',encoding='ascii')as dmap, v.open('rb')as source:
  dmap.write('ffconcat version 1.0\n')
  for i,r in enumerate(chosen):
   source.seek(r.off);rgba=source.read(r.size);assert len(rgba)==FRAME
   rgb=bytearray(400*240*3)
   for c in range(3):rgb[c::3]=rgba[c::4]
   name=f'frames/{i:06d}.ppm'
   with (out/name).open('xb')as img:img.write(b'P6\n400 240\n255\n');img.write(rgb)
   dmap.write(f"file '{name}'\noption framerate 1000\n")
   if i+1<len(pts):dmap.write(f'duration {(pts[i+1]-pts[i])/RATE:.9f}\n')
 title_out='tmnt-new-native-linux.mp4' if args.kind=='game' else 'synthetic-av-test-must-not-deliver.mp4'
 m=out/title_out
 s.run(['ffmpeg','-nostdin','-hide_banner','-v','error','-f','concat','-safe','0','-i',str(concat),
   '-i',str(w),'-map','0:v:0','-map','1:a:0','-fps_mode','vfr','-enc_time_base','1:1000',
   '-c:v','libx264','-preset','fast','-crf','15','-pix_fmt','yuv420p','-threads','2',
   '-c:a','aac','-b:a','192k','-movflags','+faststart',str(m)],check=True)
 b=json.loads(s.check_output(['ffprobe','-v','error','-show_streams','-show_format','-of','json',m]))
 vs,aud=b['streams']; dur=float(b['format']['duration'])
 assert vs['codec_name']=='h264' and aud['codec_name']=='aac'
 assert (vs['width'],vs['height'],aud['channels'],int(aud['sample_rate']))==(400,240,2,RATE)
 nframes=int(vs['nb_frames'])
 assert abs(nframes-len(pts))<=1 and abs(dur-duration)<.15,(nframes,len(pts),dur,duration)
 proc=dec(['-i',m,'-map','0:a','-vn','-f','s16le','-ac','2','-ar','48000','pipe:1'])
 assert abs(len(proc)-len(cut))<=4096*4
 sig=array.array('h',proc);rate=96000
 aud_bins=[]
 for i in range(0,len(sig)-rate//10,rate//10):
  dat=sig[i:i+rate//10];aud_bins.append(round((sum(int(z)*z for z in dat)/len(dat))**.5))
 assert any(x>40 for x in aud_bins), "no actually audible original stream"
 active_bins=0
 if args.kind=='game':
  action_first=max(0,media(busy[0][0])//4800)
  active_bins=sum(x>40 for x in aud_bins[action_first:])
  assert active_bins>=10, "insufficient captured original audio in action"
 result={'profile':args.kind,'duration_seconds':dur,'packed_video_frames':nframes,'real_submitted_frames_used':len(pts),
   'recorded_audio_blocks':len(arec),'kept_pcm_frames':len(cut)//4,
   'holds_cut':len(exc),'seconds_of_operator_hold_removed_at_source_clock':sum(y-x for x,y in exc)/RATE,
   'app_audio_rms_bins_nontrivial':sum(x>40 for x in aud_bins),'audio_rms_bins_total':len(aud_bins),
   'e1_busy_markers_in_clip':sum(x[0]>start and x[0]<end and not on_hold(x[0])for x in busy),
   'audible_action_bins_after_first_authentic_fight':active_bins,'app_capture_only':True,'no_new_frames_or_substituted_audio':True,
   'video_sha':digest(v),'audio_raw_sha':digest(a),'events_sha':digest(d/'film-events.tsv'),
   'pcm_sha':hashlib.sha256(cut).hexdigest(),'mp4_sha256':digest(m),'mp4_bytes':m.stat().st_size,
   'title_offset_seconds':media(title[0][0])/RATE if title else None,
   'main_menu_offset_seconds':media(menu[0][0])/RATE if menu else None,
   'first_busy_offset_seconds':media(busy[0][0])/RATE if busy else None,
   'clip':m.name}
 (out/'film-proof.json').write_text(json.dumps(result,indent=2)+'\n')
 print(result)
 return m

if __name__=='__main__':
 aa=argparse.ArgumentParser()
 aa.add_argument('kind',choices=('smoke','game'))
 aa.add_argument('run',type=P);aa.add_argument('work',type=P)
 encode(aa.parse_args())
