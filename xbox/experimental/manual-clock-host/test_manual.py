#!/usr/bin/env python3
"""Only the synthetic adapter fixture is launched and given test input."""
import os,pty,re,select,subprocess,sys,termios,time
from pathlib import Path
path=Path(sys.argv[1]).resolve()
assert path.name=='manual-unit' and sys.argv[1]!=''
assert 'synthetic-device-test' in path.read_bytes().decode('latin1')
m,s=pty.openpty()
a=termios.tcgetattr(s);a[3]&=~termios.ECHO;termios.tcsetattr(s,termios.TCSANOW,a)
p=subprocess.Popen([path],stdin=s,stdout=s,stderr=s,close_fds=True)
os.close(s)
buf=b''
def line(timeout=3):
 global buf
 end=time.monotonic()+timeout
 while b'\n' not in buf:
  left=end-time.monotonic()
  assert left>0 and select.select([m],[],[],left)[0],('timeout',buf)
  try:b=os.read(m,4096)
  except OSError:b=b''
  assert b,('unexpected exit',p.poll())
  buf+=b
 a,buf=buf.split(b'\n',1)
 return a.rstrip(b'\r')
def ready(n):
 a=line()
 assert a.startswith(b'TMCLOCK|ready|'),a
 out={k.decode():int(v) for k,v in re.findall(rb'(token|poll|present|native_frame|clock)=(\d+)',a)}
 assert out['poll']==out['present']==out['native_frame']==n,a
 return out
def quiet(t=.13):
 assert not buf and not select.select([m],[],[],t)[0],('advanced while held',buf)
def write(text):os.write(m,(text+'\n').encode('ascii'))
def reject(text,n,last_clock):
 write(text)
 assert line().startswith(b'TMCLOCK|reject|')
 a=ready(n)
 assert a['clock']==last_clock
 return a
def release(a,count,chord,n):
 write(f"{a['token']} {count} {chord}")
 z=line()
 assert f"poll={n}|count={count}|mask=".encode() in z,z
 assert f"|clock={a['clock']}|".encode()in z,z
 assert int(z.rsplit(b'=',1)[1])>0,z
 out=[]
 for i in range(count):
  m0=re.fullmatch(rb'frame=(\d+) held=(\d+) down=(\d+) time=(\d+)',line())
  assert m0
  row=tuple(map(int,m0.groups()));assert row[0]==n+i+1
  assert row[-1]>=a['clock']
  out.append(row)
 return out,ready(n+count)
try:
 a=ready(0);quiet(.22)
 for bad in ('hold','1 A',f"{a['token']} 0 A",f"{a['token']} 121 A","18446744073709551616 1 A"):
  a=reject(bad,0,a['clock'])
 for fmt in ("{t} 1 A+A","{t} 1 Left+Right","{t} 1 Up+Down","{t} 1 A+","{t} 1 +A","{t} 1 Right;A","{t} 1 Right|A","{t} 01 A","{t} 1 A True","{t} 1 Unknown"):
  a=reject(fmt.format(t=a['token']),0,a['clock'])
 rows,b=release(a,4,'Right+A',0)
 assert rows[0][1]==rows[0][2]!=0 and all(r[1]==rows[0][1] and not r[2] for r in rows[1:])
 quiet(.19)
 b=reject(f"{a['token']} 1 A",4,b['clock'])
 rows,c=release(b,1,'None',4);assert rows[0][1:3]==(0,0)
 quiet(.09)
 rows,d=release(c,2,'A',5);assert rows[0][1]==rows[0][2]!=0 and rows[1][2]==0
 quiet(.10)
 # The isolated clock does not inherit ~600ms of wall observation time.
 assert d['clock']-a['clock'] < 200_000_000,(d,a)
 write('Quit');assert line()==b'TMCLOCK|close|poll=7|present=7';assert p.wait(timeout=2)==0
 bad=subprocess.run([path],input=b'1 1 A\n',capture_output=True)
 assert bad.stdout==b'' and b'literal terminal required' in bad.stderr
 print('MANUAL HOST DEVICE PASS: 16 refused inputs, 7 authorized polls/7 presents, <200ms active clock after >600ms held, no tail after Quit; not gameplay')
finally:
 if p.poll() is None:p.terminate();p.wait(timeout=2)
 os.close(m)
