"""Host QA only: pick a current close-combat target or suggest bounded pad retreat.

Camera reachability means space to stand for the ordinary combo being tested,
not immunity or a claim about every special move. Contacts come from real,
current observations, not the enemy count or guessed off-screen actors.
"""
from collections import deque
from dataclasses import dataclass
from math import hypot,isfinite

PAD={'Right':(1<<4)|(1<<28),'Left':(1<<5)|(1<<29),'Up':(1<<6)|(1<<30),'Down':(1<<7)|(1<<31)}
STEPS={'Right':(1,0),'Left':(-1,0),'Up':(0,-1),'Down':(0,1)}
OPPOSITE={'Right':'Left','Left':'Right','Up':'Down','Down':'Up'}
GROUNDED=(0,1,2,5)

@dataclass(frozen=True)
class Envelope:
    left: float
    right: float
    top: float|None=None
    bottom: float|None=None
    def valid(self):
        return isfinite(self.left) and isfinite(self.right) and self.right-self.left>=36 and (
            self.top is None and self.bottom is None or self.top is not None and self.bottom is not None and
            isfinite(self.top) and isfinite(self.bottom) and self.bottom-self.top>=36)
    def admits(self,x,y,pad=0.):
        return self.left+pad<=x<=self.right-pad and (self.top is None or self.top+pad<=y<=self.bottom-pad)

@dataclass(frozen=True)
class Contact:
    frame: int
    x: float
    y: float
    hp: int
    z: float=0.

@dataclass(frozen=True)
class Observation:
    frame: int
    tick: int
    lock: int
    state: int
    hp: int
    x: float
    y: float
    camera: Envelope
    contacts: tuple[Contact,...]
    verified: bool=True

@dataclass(frozen=True)
class Choice:
    target: Contact
    stance: tuple[float,float]

@dataclass(frozen=True)
class Retreat:
    key: str
    start: tuple[float,float]
    point: tuple[float,float]
    distance: float

@dataclass(frozen=True)
class Decision:
    purpose: str
    choice: Choice|None=None
    retreat: Retreat|None=None

def fresh(o):
    return tuple(q for q in o.contacts if q.frame==o.frame and q.hp>0 and all(isfinite(v)for v in(q.x,q.y,q.z)))

def standable(o,q,radii=(36.,14.)):
    rx,ry=radii;b=o.camera
    if not(b.valid() and rx>0 and ry>0 and isfinite(rx) and isfinite(ry)):return None
    L=max(b.left,q.x-rx);R=min(b.right,q.x+rx);T=q.y-ry;B=q.y+ry
    if b.top is not None:T=max(b.top,T);B=min(b.bottom,B)
    if L>R or T>B:return None
    return max(L,min(R,o.x)),max(T,min(B,o.y))

def choose_target(o,radii=(36.,14.)):
    """Prefer a plausible stance before comparing distance to enemy centres."""
    if not o.verified:return None
    found=[]
    for i,q in enumerate(fresh(o)):
        xy=standable(o,q,radii)
        if xy is not None:found.append((hypot(xy[0]-o.x,xy[1]-o.y),hypot(q.x-o.x,q.y-o.y),i,Choice(q,xy)))
    return min(found,key=lambda a:a[:3])[-1] if found else None

def outward_for(o,q,radii):
    b=o.camera;rx,ry=radii;bad=set()
    if q.x-rx>b.right:bad.add('Right')
    if q.x+rx<b.left:bad.add('Left')
    if b.top is not None:
        if q.y-ry>b.bottom:bad.add('Down')
        if q.y+ry<b.top:bad.add('Up')
    return bad

def pick_retreat(o,camera_target,can_walk):
    """Initial legal waypoint only. A supplied native-physics oracle must agree."""
    if not o.camera.valid():return None
    opts=[];bad=outward_for(o,camera_target,(36.,14.));bx,by=o.x,o.y
    for face,(dx,dy) in STEPS.items():
        if face in bad:continue
        for n in (48.,32.,20.):
            x,y=bx+n*dx,by+n*dy
            # A point near the witnessed edge is allowed. If Y is unknown,
            # only the independent movement check can admit vertical motion.
            if not o.camera.admits(x,y):continue
            farther=hypot(x-camera_target.x,y-camera_target.y)-hypot(bx-camera_target.x,by-camera_target.y)
            if farther<9:continue
            best=int(OPPOSITE[face]in bad)
            opts.append((-best,-farther,n,face,(x,y)))
    for _,_,n,face,xy in sorted(opts):
        if can_walk((bx,by),xy):return Retreat(face,(bx,by),xy,n)
    return None

class CombatGuard:
    """Requires evidence of consumed outward pad input and no movement.

    The caller owns input. `inspect` yields suggestions and never emits a key.
    Call reset for cutscenes, defeats, target-domain changes or handoffs.
    """
    def __init__(self):
        self.history=deque(maxlen=16);self.button_ticks=deque(maxlen=240);self.last_tick=-1
        self.last_frame=-1;self.scene=None;self.plan=None;self.start_tick=0;self.last_motion=0
        self.best=0.;self.cool=0;self.settle=0;self.attempts=0;self.plan_hp=0
    def reset(self):
        self.history.clear();self.button_ticks.clear();self.last_tick=-1;self.last_frame=-1
        self.scene=None;self.plan=None;self.cool=0;self.settle=0;self.attempts=0
    def consumed(self,first,count,held,normal=True):
        if not normal or first<0 or not 1<=count<=30 or first<=self.last_tick:
            self.history.clear();self.button_ticks.clear();self.last_tick=max(self.last_tick,first);return
        self.last_tick=first+count-1;h=held&0xffffffff
        self.button_ticks.extend((first+a,h)for a in range(count))
    def _stalled(self,o,q,bad):
        rows=[r for r in self.history if o.tick-r.tick<=152]
        if len(rows)<9 or rows[-1].tick-rows[0].tick<96 or not bad:return False
        if max(r.x for r in rows)-min(r.x for r in rows)>4 or max(r.y for r in rows)-min(r.y for r in rows)>4:return False
        if any(r.hp!=o.hp or r.state not in GROUNDED or r.camera!=o.camera for r in rows):return False
        for r in rows:
            pool=fresh(r)
            if not pool:return False
            v=min(pool,key=lambda c:hypot(c.x-q.x,c.y-q.y))
            if v.hp!=q.hp or hypot(v.x-q.x,v.y-q.y)>10:return False
        proof=[t for t,h in self.button_ticks if rows[0].tick<t<=o.tick and any(h&PAD[k] and not h&PAD[OPPOSITE[k]]for k in bad)]
        return len(proof)>=32 and proof[-1]-proof[0]>=36
    def inspect(self,o,can_walk):
        if not o.verified or o.hp<=0 or o.frame<0 or o.tick<0 or o.lock<0 or not o.camera.valid() or not all(isfinite(v)for v in(o.x,o.y)):
            self.reset();return Decision('unchanged')
        if self.scene!=o.lock:
            self.history.clear();self.plan=None;self.attempts=0;self.settle=self.cool=0;self.scene=o.lock
        if o.frame<=self.last_frame:return Decision('hold')if self.plan else Decision('unchanged')
        if self.history and (o.tick<=self.history[-1].tick or o.tick-self.history[-1].tick>25 or o.camera!=self.history[-1].camera):
            self.history.clear();self.plan=None
        self.last_frame=o.frame
        targets=fresh(o);hit=choose_target(o)
        if not targets or o.state not in GROUNDED:
            self.plan=None;self.history.clear();return Decision('unchanged')
        if hit:
            self.plan=None;self.history.clear();self.settle=0
            return Decision('target',choice=hit)
        if o.tick<self.settle:return Decision('hold')
        if self.plan:
            p=self.plan;dx,dy=STEPS[p.key];move=(o.x-p.start[0])*dx+(o.y-p.start[1])*dy
            drift=abs((o.x-p.start[0])*dy+(o.y-p.start[1])*dx)
            if move>self.best+1:self.best=move;self.last_motion=o.tick
            if move>=p.distance-5:
                self.plan=None;self.history.clear();self.settle=o.tick+24;self.cool=o.tick+92
                return Decision('hold')
            remaining=(p.point[0],o.y)if dx else (o.x,p.point[1])
            if drift>5 or o.hp!=self.plan_hp or move<-8 or o.tick-self.start_tick>220 or o.tick-self.last_motion>96 or not can_walk((o.x,o.y),remaining):
                self.plan=None;self.history.clear();self.cool=o.tick+80;return Decision('unchanged')
            return Decision('retreat',retreat=p)
        if o.tick<self.cool or self.attempts>=2:return Decision('unchanged')
        self.history.append(o);q=min(targets,key=lambda c:hypot(c.x-o.x,c.y-o.y));bad=outward_for(o,q,(36.,14.))
        if not self._stalled(o,q,bad):return Decision('unchanged')
        self.plan=pick_retreat(o,q,can_walk);self.history.clear()
        if not self.plan:
            self.cool=o.tick+92;return Decision('unchanged')
        self.start_tick=self.last_motion=o.tick;self.best=0.;self.attempts+=1;self.plan_hp=o.hp
        return Decision('retreat',retreat=self.plan)
