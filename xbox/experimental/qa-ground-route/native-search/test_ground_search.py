"""Synthetic controls for the pure route search. No guest, game data or devices."""
from math import ceil
import unittest
from ground_search import find_route,verified_forward

class Space:
    x_min=0.;x_max=260.
    def __init__(self,walls=(),bottom=110.,top=0.):
        self.walls=walls;self.top=top;self.bottom=bottom
    def walk(self,a,b):
        dx=b[0]-a[0];dy=b[1]-a[1]
        if dx and dy:return False
        n=max(1,ceil((abs(dx)+abs(dy))*2))
        def good(x,y):
            return 0<=x<=260 and self.top<=y<=self.bottom and not any(l<=x<=r and t<=y<=b for l,t,r,b in self.walls)
        return all(good(a[0]+dx*i/n,a[1]+dy*i/n)for i in range(n+1))
    def rays(self,p,dx,dy,n):
        for i in range(1,n+1):
            if not self.walk((p[0]+dx*(i-1),p[1]+dy*(i-1)),(p[0]+dx*i,p[1]+dy*i)):return i-1
        return n

class SearchTests(unittest.TestCase):
    def test_small_turn_no_coarse_minimum(self):
        w=Space(((45,0,100,34),));q=find_route(w,(40.,32.)).plan
        self.assertIsNotNone(q);self.assertLess(q.waypoint-32,15);self.assertGreater(q.waypoint,34)
        self.assertTrue(verified_forward(w,q,(40.,q.waypoint)))
    def test_near_native_camera_edge_offset_can_fit(self):
        w=Space(((82,0,155,58),),bottom=66.)
        q=find_route(w,(79.,55.)).plan
        self.assertIsNotNone(q);self.assertTrue(59<=q.waypoint<=63);self.assertLess(q.waypoint-55,10)
    def test_mirrored_heading_and_upward_route(self):
        w=Space(((115,36,167,110),));q=find_route(w,(173.,42.),-1).plan
        self.assertIsNotNone(q);self.assertLess(q.waypoint,36);self.assertLess(q.finish,q.origin[0])
        self.assertTrue(verified_forward(w,q,(173.,q.waypoint)))
    def test_short_backtrack_can_expose_a_different_corridor(self):
        w=Space(((64,0,110,45),(57,36,63,71)))
        q=find_route(w,(60.,32.)).plan;self.assertIsNotNone(q)
        self.assertLess(q.retreat,57);self.assertGreater(q.waypoint,71)
        self.assertTrue(all(w.walk(a,b)for a,b in zip((q.origin,*q.points()),q.points())))
    def test_too_narrow_band_is_not_a_usable_pad_plan(self):
        w=Space(((45,0,120,48),(45,52,120,110)))
        q=find_route(w,(39.,45.));self.assertIsNone(q.plan)
        self.assertIn(q.state,('no-safe-corridor','budget'))
    def test_already_clear_preserves_the_ordinary_route(self):
        self.assertEqual(find_route(Space(),(80.,40.)).state,'straight')
    def test_over_budget_or_invalid_does_not_invent_a_path(self):
        with_wall=Space(((60,0,155,85),))
        self.assertEqual(find_route(with_wall,(50.,35.),budget=10).state,'budget')
        self.assertEqual(find_route(Space(),(float('nan'),40.)).state,'inadmissible')
        self.assertEqual(find_route(Space(),(257.,40.)).state,'little-forward-room')
    def test_invalid_oracle_range_cannot_bypass_the_search_limits(self):
        class Unqualified(Space):
            def rays(self,p,dx,dy,n):return 1000000000
        w=Unqualified(((45,0,100,34),))
        self.assertEqual(find_route(w,(40.,32.)).state,'unverified-ray')
    def test_actual_position_must_still_pass_the_native_oracle(self):
        w=Space(((45,0,100,34),));q=find_route(w,(40.,32.)).plan
        fail=Space(((45,0,100,60),));self.assertFalse(verified_forward(fail,q,(40.,q.waypoint)))
        self.assertFalse(verified_forward(w,q,(40.,32.)))
        self.assertFalse(verified_forward(w,q,(q.finish+1,q.waypoint)))

if __name__=='__main__':unittest.main(verbosity=2)
