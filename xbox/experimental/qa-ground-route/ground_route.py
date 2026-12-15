"""Optional host-QA ground route selection, not linked into the Xbox game.

Callers provide externally observed position and a geometry oracle. This module
has no filesystem, process, emulator, input, save, or game-state API.
"""
from dataclasses import dataclass

@dataclass(frozen=True)
class Plan:
    origin: tuple[float,float]
    retreat: float
    lane: float
    finish: float
    height: float

def choose(ground,probe,point,box):
    _,_,x,y,state,cam=point
    cy=ground.camera_center_y(cam+240);z=ground.level(x,y)
    if state not in(0,1,2) or cy is None or z is None or z<0 or z>=32767 or not cam+24<=x<cam+452:return None
    camera=(cam,cy-135);want=min(x+132,cam+458)
    if want-x<82:return None
    low=cy-135-box[1]+6;high=cy+135-box[1]-box[3]-6
    # Try lateral exit first, then a bounded ordinary backtrack in the
    # same visible area. Retain safe overshoot on the lateral axis.
    count=0
    for b in (0,16,32,48,64,96,128):
        bx=x-b
        if bx<cam+24:continue
        if b and not probe.clear((x,y),z,camera,[(bx-4,y)]):continue
        for d in (*range(24,85,4),96,112,128):
            for off in (d,-d):
                yy=y+off
                if not low<=yy<=high:continue
                count+=1
                if count>236:return None
                def path(rx,ry):return [(rx,y),(rx,ry),(want,ry)] if b else [(x,ry),(want,ry)]
                if not probe.clear((x,y),z,camera,path(bx,yy)):continue
                # Ground coordinates are only sampled every 12 ticks. A
                # plan must admit a small over/undershoot rather than need
                # impossible pixel-perfect pad stops.
                if all(probe.clear((x,y),z,camera,path(rx,ry))for rx in ((bx-4,bx+4)if b else (x,))for ry in (yy-5,yy+5)):
                    return Plan((x,y),bx,yy,want,z)
    return None

class Guide:
    def __init__(self,probe):
        self.probe=probe;self.route=None;self.phase=None;self.last=-1;self.tried=None
        self.starts=0;self.completed=0;self.aborted=0;self.since=None;self.best=0;self.best_at=0
    def reset(self,forget=False,aborted=False):
        if aborted and self.route:self.aborted+=1
        self.route=None;self.phase=None;self.last=-1
        if forget:self.tried=None;self.since=None
    def action(self,lane):
        point=lane.point;g=lane.fields.get(lane.st);box=g.boxes.get(lane.hero)if g else None
        if not (point and box and lane.play and lane.unlock and lane.room)or lane.route:
            self.reset(aborted=True);return None
        f,t,x,y,state,cam=point
        if state not in (0,1,2):
            if self.route:self.reset(aborted=True)
            return None
        if not self.route:
            if not lane._stalled():return None
            cy=g.camera_center_y(cam+240)
            if cy is None or g.lanes(x,y,box,g.level(x,y),cam,[]):return None # Keep normal direct grid guide.
            cell=(lane.st,int(x//8),int(y//8))
            if self.tried and self.tried[0]==cell and t-self.tried[1]<480:return None
            self.tried=(cell,t)
            r=choose(g,self.probe,point,box)
            if not r:return None
            self.route=r;self.starts+=1;self.since=t;self.best_at=t
            self.phase='retreat' if r.retreat<r.origin[0] else 'lateral'
            self.best=abs(r.retreat-x) if self.phase=='retreat' else abs(r.lane-y)
        if f==self.last:return (),0,'wait for next actual grounded pad sample'
        self.last=f;r=self.route
        if t-self.since>900 or t-self.best_at>160 or abs(y-r.origin[1])>148 or x<cam+18:
            self.reset(aborted=True);return None
        if self.phase=='retreat':
            d=x-r.retreat
            if -10<=d<=4:
                self.phase='lateral';self.best=abs(r.lane-y);self.best_at=t
            elif d<-10:
                self.reset(aborted=True);return None
            else:
                if d<self.best-1:self.best=d;self.best_at=t
                return ('Left',),max(2.2,min(5.3,d/2.4)),'normal retreat to a native-verified open lane'
        if self.phase=='lateral':
            d=r.lane-y
            if abs(d)<self.best-1:self.best=abs(d);self.best_at=t
            if abs(d)<=6:
                cy=g.camera_center_y(cam+240)
                if cy is not None and self.probe.clear((x,y),r.height,(cam,cy-135),[(r.finish,y)]):
                    self.phase='pass';self.best=x;self.best_at=t
                elif abs(d)<=1.3:
                    self.reset(aborted=True);return None
            if self.phase=='lateral':return ('Down' if d>0 else 'Up',),max(2.25,min(5.3,abs(d)/2.2)),'normal lateral pad to clear authored collision'
        if abs(y-r.lane)>8:
            self.reset(aborted=True);return None
        if x>=r.finish-4:
            self.completed+=1;self.reset();return None
        if x>self.best+1:self.best=x;self.best_at=t
        return ('Right',),5.6,'normal walk through the native-verified clear lane'
