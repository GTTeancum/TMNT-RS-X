#!/usr/bin/env python3
"""Synthetic screen/audio timing control only. Never launch the game."""
from pathlib import Path as P
import argparse,array,json,os,shlex,subprocess as s,tempfile,sys
H=P(__file__).resolve().parent

def run(*args,**kw):return s.run([str(v)for v in args],check=True,**kw)
def output(*args):return s.check_output([str(v)for v in args])
parser=argparse.ArgumentParser()
parser.add_argument('--cflags',help='SDL2 C include flags; otherwise use pkg-config')
parser.add_argument('--libs',help='SDL2 link flags; otherwise use pkg-config')
a=parser.parse_args()
cf=shlex.split(a.cflags) if a.cflags is not None else shlex.split(output('pkg-config','--cflags','sdl2').decode())
ln=shlex.split(a.libs) if a.libs is not None else shlex.split(output('pkg-config','--libs','sdl2').decode())
with tempfile.TemporaryDirectory(prefix='tmnt-film-synthetic-')as temp:
 d=P(temp)
 ex=d/'film-fixture'
 run('cc','-O2','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=undefined','-pthread',*cf,H/'film.c',H/'film-fixture.c',*ln,'-lm','-o',ex)
 run(ex,cwd=d,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_RENDER_DRIVER':'software','SDL_AUDIODRIVER':'dummy'})
 rejects=s.run([sys.executable,'-B',H/'film-encode.py','game',d,d/'must-not-exist'],capture_output=True)
 assert rejects.returncode!=0 and not (d/'must-not-exist').exists()
 run(sys.executable,'-B',H/'film-encode.py','smoke',d,d/'synthetic')
 mv=d/'synthetic/synthetic-av-test-must-not-deliver.mp4'
 p=output('ffmpeg','-nostdin','-v','error','-i',mv,'-map','0:v',
          '-vf','crop=40:40:180:100,scale=1:1:flags=area','-fps_mode','passthrough',
          '-pix_fmt','rgb24','-f','rawvideo','-an','pipe:1')
 frames=json.loads(output('ffprobe','-v','error','-select_streams','v:0','-show_frames','-show_entries',
                          'frame=best_effort_timestamp_time','-of','json',mv))['frames']
 pcm=array.array('h');pcm.frombytes(output('ffmpeg','-nostdin','-v','error','-i',mv,'-map','0:a','-f','s16le','-ac','1','-vn','pipe:1'))
 assert len(frames)==len(p)//3
 def starts(mask):return [i for i,x in enumerate(mask) if x and (not i or not mask[i-1])]
 v=[float(frames[i]['best_effort_timestamp_time'])for i in starts([p[j]>170 and p[j+1]<100 for j in range(0,len(p),3)])]
 n=240
 snd=[i*n/48000 for i in starts([sum(int(x)*x for x in pcm[j:j+n])/n>1500**2 for j in range(0,len(pcm)-n,n)])]
 assert len(v)==len(snd)==2,(v,snd)
 off=[round((x-y)*1000,1)for x,y in zip(snd,v)]
 assert max(map(abs,off))<50,off
 print('Synthetic SDL timing PASS; decoded audio vs visible onset offsets in ms:',off)
