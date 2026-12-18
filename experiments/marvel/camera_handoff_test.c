#include "camera_handoff.h"

#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdio.h>

enum {CAM=10, INTRO=21, NEXT=22, BOSS=35};
static const MarvelCameraPath path={560,5400,672,480,270};

int main(void)
{
    MarvelCameraHandoff s, rejected, delayed, locked;
    MarvelCameraBlockGeometry a,b,c,d;
    MarvelCameraObservation o={
        .serial=1,.active_camera=CAM,.observed_owner=INTRO,.camera_center_x=560,
        .camera_center_y=670,.live_path_ratio=0,.authority=true
    };
    MarvelCameraEvent e;
    assert(marvel_camera_geometry(path,320,535,0,0,480,270,2,&a));
    assert(marvel_camera_geometry(path,570,536,0,0,0,0,0,&b));
    assert(marvel_camera_geometry(path,808,536,0,0,480,270,0,&c));
    assert(marvel_camera_geometry(path,5128,536,0,0,480,270,0,&d));
    assert(a.trigger_ratio == -FLT_MAX && a.midpoint_ratio == 0);
    assert(b.trigger_ratio == .034793395549058914f && b.midpoint_ratio == .05165289342403412f);
    assert(c.trigger_ratio == .0839669480919838f && d.trigger_ratio > c.trigger_ratio);
    assert(b.path_min == b.midpoint_ratio && b.path_max == b.midpoint_ratio);
    assert(b.inset_left == 798 && b.inset_right == 822 && b.inset_top == 659 && b.inset_bottom == 683);
    assert(marvel_camera_handoff_init(&s,path,b,0,CAM,INTRO,NEXT));
    assert(!marvel_camera_handoff_observe(&s,o).kind);
    o.observed_block_fsm_done=true;
    o.observed_owner=NEXT; o.serial++;
    assert(!marvel_camera_handoff_observe(&s,o).kind);
    o.observed_owner=INTRO; o.active_camera=999; o.serial++;
    assert(!marvel_camera_handoff_observe(&s,o).kind);
    o.active_camera=CAM; o.authority=false; o.serial++;
    assert(!marvel_camera_handoff_observe(&s,o).kind);
    o.authority=true; o.serial++;
    e=marvel_camera_handoff_observe(&s,o);
    assert(e.kind==MARVEL_CAMERA_REPROJECT_AND_UPDATE_GROUP && e.block_id==INTRO);
    assert(e.path_ratio==0 && e.projected_center_x==560 && e.projected_center_y==672);
    assert(s.owns==INTRO);
    assert(!marvel_camera_handoff_release(&s,CAM,INTRO,false).kind);
    assert(!marvel_camera_handoff_release(&s,CAM,NEXT,true).kind);
    assert(marvel_camera_handoff_release(&s,CAM,INTRO,true).kind==MARVEL_CAMERA_RELEASED);
    assert(!s.owns);
    o.observed_owner=0; o.live_path_ratio=.05f;
    assert(!marvel_camera_handoff_observe(&s,o).kind); /* No same-tick release→acquire. */
    o.serial++; o.live_path_ratio=0;
    assert(!marvel_camera_handoff_observe(&s,o).kind);
    o.serial++; o.live_path_ratio=INFINITY;
    assert(!marvel_camera_handoff_observe(&s,o).kind);
    o.serial++; o.live_path_ratio=b.trigger_ratio;
    assert(!marvel_camera_handoff_observe(&s,o).kind);
    o.serial++; o.live_path_ratio=nextafterf(b.trigger_ratio,1.0f); o.cutscene_takes_camera=true;
    assert(!marvel_camera_handoff_observe(&s,o).kind);
    o.serial++; o.cutscene_takes_camera=false; o.cheat_blocks_acquisition=true;
    assert(!marvel_camera_handoff_observe(&s,o).kind);
    o.serial++; o.cheat_blocks_acquisition=false;
    e=marvel_camera_handoff_observe(&s,o);
    assert(e.kind==MARVEL_CAMERA_REQUEST_NEXT && e.block_id==NEXT);
    assert(!marvel_camera_handoff_block_tick(&s,CAM,NEXT,true,.016f,810,672,b.midpoint_ratio).kind);
    assert(!marvel_camera_handoff_acquisition(&s,CAM,BOSS,true).kind);
    rejected=s;
    assert(marvel_camera_handoff_acquisition(&rejected,CAM,NEXT,false).kind==MARVEL_CAMERA_CONSUMED_REJECTED);
    o.serial++;
    assert(!marvel_camera_handoff_observe(&rejected,o).kind); /* Popped, not re-attempted. */
    assert(marvel_camera_handoff_acquisition(&s,CAM,NEXT,true).kind==MARVEL_CAMERA_ACQUIRED_NEXT);
    assert(s.owns==NEXT);
    assert(!marvel_camera_handoff_block_tick(&s,CAM,NEXT,false,.016f,810,672,b.midpoint_ratio).kind);
    assert(!marvel_camera_handoff_block_tick(&s,CAM,INTRO,true,.016f,810,672,b.midpoint_ratio).kind);
    assert(!marvel_camera_handoff_block_tick(&s,CAM,NEXT,true,.016f,797.99f,672,.04f).kind);
    assert(!marvel_camera_handoff_block_tick(&s,CAM,NEXT,true,.016f,822,672,.04f).kind);
    assert(!marvel_camera_handoff_block_tick(&s,CAM,NEXT,true,.016f,810,683,
                   nextafterf(b.midpoint_ratio,0)).kind);
    delayed=s; delayed.next_delay=.01f;
    assert(!marvel_camera_handoff_block_tick(&delayed,CAM,NEXT,true,.016f,798,659,.04f).kind);
    assert(marvel_camera_handoff_block_tick(&delayed,CAM,NEXT,true,.016f,798,659,.04f).kind
           ==MARVEL_CAMERA_START_NEXT_WAVES);
    assert(marvel_camera_handoff_block_tick(&s,CAM,NEXT,true,.016f,810,683,b.midpoint_ratio).kind
           ==MARVEL_CAMERA_START_NEXT_WAVES);
    assert(!marvel_camera_handoff_block_tick(&s,CAM,NEXT,true,.016f,810,672,b.midpoint_ratio).kind);
    assert(marvel_camera_handoff_init(&locked,path,b,0,CAM,BOSS,NEXT));
    o.serial+=10; o.observed_owner=BOSS; o.observed_block_fsm_done=true; o.observed_never_unlock=true;
    assert(!marvel_camera_handoff_observe(&locked,o).kind && locked.owns==BOSS);
    puts("PASS: authored waypoint geometry, independent Done/release/acquire/activation, strict boundaries and real NeverUnlock guard");
    return 0;
}
