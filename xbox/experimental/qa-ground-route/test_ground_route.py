"""Synthetic-only QA. No game, emulator, media, or user inputs."""
from types import SimpleNamespace as NS
import unittest
from ground_route import Guide,choose

COLLIDER=(-8,-8,16,16)

class Ground:
    boxes={'Test participant':COLLIDER}
    def camera_center_y(self,x):return 140
    def level(self,x,y):return 0
    def lanes(self,*args):return []

class Oracle:
    def __init__(self,mode,vertical=1):self.mode=mode;self.vertical=vertical;self.checks=0
    def clear(self,xy,z,camera,points):
        self.checks+=1
        if self.mode=='blocked':return False
        if len(points)==1:return True
        expected=3 if self.mode=='backs-up' else 2
        return len(points)==expected and (points[-1][1]-xy[1])*self.vertical>=40

def observations(p=(1,20,230,130,1,0)):
    return NS(point=p,fields={1:Ground()},st=1,hero='Test participant',play=True,unlock=True,room=True,route=None,_stalled=lambda:True)

class PolicyTests(unittest.TestCase):
    def test_direct_lane_keeps_forward_position(self):
        t=observations();o=Oracle('easy-turn');q=choose(t.fields[1],o,t.point,COLLIDER)
        self.assertEqual(q.retreat,q.origin[0]);self.assertGreater(q.lane,q.origin[1]);self.assertGreater(q.finish,q.origin[0]+100)
    def test_generic_detour_and_reversed_vertical_variation(self):
        for d in (1,-1):
            t=observations();g=Guide(Oracle('backs-up',d));self.assertEqual(g.action(t)[0],('Left',));p=g.route
            self.assertEqual(g.action(t)[0],()) # Must wait for a new real position.
            t.point=(2,40,p.retreat,130,1,0);self.assertEqual(g.action(t)[0],(('Down',) if d==1 else ('Up',)))
            t.point=(3,60,p.retreat,p.lane,1,0);self.assertEqual(g.action(t)[0],('Right',))
            t.point=(4,80,p.finish,p.lane,1,0);self.assertIsNone(g.action(t));self.assertEqual(g.completed,1)
    def test_refuses_plan_when_not_a_verified_ground_stall(self):
        o=Oracle('easy-turn');g=Guide(o);t=observations();t.unlock=False;self.assertIsNone(g.action(t));t.unlock=True
        t._stalled=lambda:False;self.assertIsNone(g.action(t));t._stalled=lambda:True
        t.point=(1,20,230,130,4,0);self.assertIsNone(g.action(t));self.assertEqual(o.checks,0)
    def test_no_legal_path_does_not_spin(self):
        o=Oracle('blocked');g=Guide(o);t=observations();self.assertIsNone(g.action(t));checks=o.checks
        t.point=(2,40,230,130,1,0);self.assertIsNone(g.action(t));self.assertEqual(o.checks,checks)
    def test_external_state_change_cancels_without_key(self):
        g=Guide(Oracle('easy-turn'));t=observations();self.assertEqual(g.action(t)[0],('Down',));t.play=False
        self.assertIsNone(g.action(t));self.assertEqual(g.aborted,1)

if __name__=='__main__':unittest.main()
