"""Generic detached QA route search. No game, process, asset or input access.

The caller provides an exact, qualified walk oracle and original observations.
A route certifies the ordinary same-floor geometry of a bounded corridor only.
"""
from dataclasses import dataclass
from math import floor,isfinite

@dataclass(frozen=True)
class Plan:
    origin: tuple[float,float]
    retreat: float
    waypoint: float
    finish: float
    clearance: float
    heading: int
    checks: int
    def points(self):
        x,y=self.origin
        return ((self.retreat,y),(self.retreat,self.waypoint),(self.finish,self.waypoint)) if self.retreat!=x else ((x,self.waypoint),(self.finish,self.waypoint))

@dataclass(frozen=True)
class Search:
    state: str
    plan: Plan|None
    checks: int

def find_route(oracle,xy,heading=1,*,budget=2400):
    """Try bidirectional lateral offsets and a bounded inward backtrack.

    Inspect 1px-spaced offsets starting at 0, bounded by the native oracle's
    reachable rays. Accept only a waypoint with multiple independently checked
    nearby stances, not an assumed coarse range or an exact sub-pixel stop.
    """
    x,y=xy
    if type(heading)is not int or heading not in (-1,1) or type(budget)is not int or not 10<=budget<=5000:
        return Search('inadmissible',None,0)
    if not all(isfinite(v)for v in(x,y,oracle.x_min,oracle.x_max)) or oracle.x_min>=oracle.x_max:
        return Search('inadmissible',None,0)
    xb=oracle.x_max if heading==1 else oracle.x_min
    room=min(134,heading*(xb-x)-3)
    if room<66:return Search('little-forward-room',None,0)
    finish=x+heading*room;checks=0;cache={}
    def leg(p,q):
        nonlocal checks
        k=(*p,*q)
        if k not in cache:
            if checks>=budget:return False
            checks+=1;cache[k]=oracle.walk(p,q)
        return cache[k]
    if not leg(xy,xy):return Search('inadmissible',None,checks)
    if leg(xy,(finish,y)):return Search('straight',None,checks)
    maxback=oracle.rays(xy,-heading,0,96)
    if type(maxback)is not int or not 0<=maxback<=96:return Search('unverified-ray',None,checks)
    backs=list(range(0,maxback+1,4))
    if maxback>=1 and maxback not in backs:backs.append(maxback)
    for back in backs:
        bx=x-heading*back;here=(bx,y)
        if back and not leg(xy,here):continue
        up=oracle.rays(here,0,-1,112);down=oracle.rays(here,0,1,112)
        if not all(type(n)is int and 0<=n<=112 for n in(up,down)):continue
        # No minimum step or grid-derived top/bottom rejection. The original
        # movement model decides. Tune pad readability by testing a small
        # width around a candidate, not throwing away the nearby candidates.
        candidates=[0]
        for n in range(1,max(up,down)+1):
            if n<=down:candidates.append(n)
            if n<=up:candidates.append(-n)
        for displacement in candidates:
            if checks>=budget:return Search('budget',None,checks)
            yy=y+displacement
            if not leg(here,(bx,yy)) or not leg((bx,yy),(finish,yy)):continue
            width=3.
            ok=True
            for i in (-3.,-2.,-1.,-.5,.5,1.,2.,3.):
                target_y=yy+i
                if not leg(here,(bx,target_y)) or not leg((bx,target_y),(finish,target_y)):
                    ok=False;break
            if ok:
                # The actor can slightly overshoot a retreat on ordinary
                # input. Two sides must also have a certified turn here.
                for e in ((-2.,2.)if back else ()):
                    qx=bx+e
                    if not (leg(xy,(qx,y)) and leg((qx,y),(qx,yy)) and leg((qx,yy),(finish,yy))):ok=False;break
            if ok:return Search('detour',Plan(xy,bx,yy,finish,width,heading,checks),checks)
    return Search('budget' if checks>=budget else 'no-safe-corridor',None,checks)

def verified_forward(oracle,plan,actual):
    """The real next sample, not the prediction, must allow ordinary forward."""
    x,y=actual
    if not all(isfinite(v)for v in(x,y)):return False
    if abs(y-plan.waypoint)>plan.clearance+1:return False
    if (plan.finish-x)*plan.heading<=0:return False
    return oracle.walk(actual,(plan.finish,y))
