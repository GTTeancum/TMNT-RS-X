"""Host-only synthetic controls. No game, no files, no hardware input."""
import unittest
from combat_target import CombatGuard,Contact,Envelope,Observation,PAD,choose_target,pick_retreat

def row(t,x,y=80,hp=9,block=5,targets=None,state=1,scene=None,verified=True):
    camera=scene or Envelope(0,300)
    listed=targets if targets is not None else ((360,91,2),)
    contacts=tuple(c if isinstance(c,Contact)else Contact(t,*c)for c in listed)
    return Observation(t,t,block,state,hp,x,y,camera,contacts,verified)

def walk(g,d='Right',start=12,count=12,end=None,not_moving=True,path=None,**kw):
    out=[]
    for i in range(count):
        t=start+12*i;g.consumed(t-11,12,PAD[d])
        x=kw.get('x',300)+(0 if not_moving else -i)
        o=row(t,x,targets=kw.get('targets'),block=kw.get('block',5),state=kw.get('state',1))
        r=g.inspect(o,path or (lambda a,b:a[1]==b[1]));out.append(r)
        if end and r.purpose==end:return t,r
    return out

class TargetTests(unittest.TestCase):
    def test_closer_outside_enemy_yields_to_another_current_contact(self):
        # Centre distance would pick x345, which has no ordinary attack
        # stance in the camera. A more distant reachable actor is usable.
        o=row(1,298,targets=((345,80,1),(224,93,2)))
        self.assertEqual(choose_target(o).target.x,224)
        self.assertIsNone(choose_target(row(2,298,targets=((345,80,1),Contact(1,224,93,2)))))
    def test_actor_outside_camera_can_still_have_a_normal_attack_stance(self):
        o=row(1,286,targets=((325,80,2),));q=choose_target(o)
        self.assertEqual(q.target.x,325);self.assertTrue(o.camera.admits(*q.stance))
    def test_unknown_y_must_not_fabricate_a_vertical_wall(self):
        self.assertIsNone(choose_target(row(1,140,targets=((140,200,3),),scene=Envelope(0,300,0,150))))
        self.assertIsNotNone(choose_target(row(1,140,targets=((140,200,3),))))
    def test_real_consumed_no_progress_takes_bounded_step_inward(self):
        g=CombatGuard();t,p=walk(g,end='retreat');self.assertGreaterEqual(t,108)
        self.assertEqual(p.retreat.key,'Left');self.assertLessEqual(p.retreat.distance,48)
        self.assertEqual(g.inspect(row(t,300),lambda a,b:True).purpose,'hold')
        x=p.retreat.point[0];self.assertEqual(g.inspect(row(t+12,x),lambda a,b:True).purpose,'hold')
        self.assertEqual(g.inspect(row(t+24,x,targets=((x+28,80,2),)),lambda a,b:True).purpose,'target')
    def test_mirrored_edge_and_inward_move_are_stage_independent(self):
        g=CombatGuard();_,p=walk(g,d='Left',x=0,targets=((-55,93,3),),end='retreat',block=98)
        self.assertEqual(p.retreat.key,'Right');self.assertGreater(p.retreat.point[0],0)
    def test_no_target_injection_or_native_outward_evidence_means_no_retreat(self):
        for opts in ({'state':3},{'not_moving':False},{'targets':()},{'d':'Left'},{'path':lambda a,b:False}):
            actual=walk(CombatGuard(),**opts)
            self.assertNotIn('retreat',[a.purpose for a in actual])
        g=CombatGuard()
        for t in range(12,165,12):
            g.consumed(t-11,12,PAD['Right'],normal=False)
            self.assertEqual(g.inspect(row(t,300),lambda a,b:True).purpose,'unchanged')
    def test_cancel_on_hurt_or_fresh_reachable_contact(self):
        g=CombatGuard();t,_=walk(g,end='retreat')
        self.assertEqual(g.inspect(row(t+12,310,hp=8),lambda a,b:True).purpose,'unchanged');self.assertIsNone(g.plan)
        g=CombatGuard();t,_=walk(g,end='retreat')
        self.assertEqual(g.inspect(row(t+12,290,targets=((274,85,2),)),lambda a,b:True).purpose,'target');self.assertIsNone(g.plan)
    def test_refuse_unsafe_or_disconnected_waypoints_and_expire_no_motion(self):
        o=row(1,300);self.assertIsNone(pick_retreat(o,o.contacts[0],lambda a,b:False))
        g=CombatGuard();t,_=walk(g,end='retreat');self.assertEqual(g.inspect(row(t+120,300),lambda a,b:True).purpose,'unchanged')
        self.assertIsNone(g.plan)
        for d in (1,2,3):self.assertEqual(g.inspect(row(t+120+12*d,300,verified=False),lambda a,b:True).purpose,'unchanged')

if __name__=='__main__':unittest.main(verbosity=2)
