#include "late_bug_spawn.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static MarvelLateBody at(float x, float y, float z, float vz, bool enabled, bool contact,
                         MarvelLateClip clip, bool finished)
{
    return (MarvelLateBody){{x,y,z},{0,0,vz},enabled,contact,clip,finished};
}

static bool near(float a, float b)
{
    return fabsf(a - b) < .002f;
}

static MarvelLateSpawnConfig config(MarvelLateSpawnKind kind)
{
    if (kind == MARVEL_LATE_DROP_BOUNCE)
        return (MarvelLateSpawnConfig){kind,270,45,60,150,800,-1800,60,true};
    return (MarvelLateSpawnConfig){kind,270,0,40,370,800,-1800,60,true};
}

static void bounce_route(void)
{
    MarvelLateSpawn s;
    MarvelLateSpawnConfig cfg = config(MARVEL_LATE_DROP_BOUNCE);
    MarvelLateBody begin = at(680,744,0,0,true,true,MARVEL_LATE_CLIP_IDLE,false);
    MarvelLateCommand c;
    assert(marvel_late_spawn_init(&s,&cfg));
    assert(!marvel_late_spawn_start(&s,begin,false).events);
    assert(marvel_late_spawn_prepare(&s).events == MARVEL_LATE_PLAYFIELD_OFF);
    assert(!marvel_late_spawn_prepare(&s).events);
    c = marvel_late_spawn_start(&s,begin,false);
    assert(c.events == MARVEL_LATE_DROP && c.write_position && !c.write_motion &&
           c.position.x == 680 && c.position.y == 744 && c.position.z == 290 &&
           c.clip == MARVEL_LATE_CLIP_DOWN && c.play_clip);
    assert(!marvel_late_spawn_start(&s,begin,false).events);
    assert(!marvel_late_spawn_outer_tick(&s,false).events);
    assert(!marvel_late_spawn_nested_tick(&s,at(680,744,0,0,false,true,MARVEL_LATE_CLIP_DOWN,false)).events);
    assert(s.waiting_for_collision_update);
    assert(!marvel_late_spawn_nested_tick(&s,at(680,744,0,0,true,true,MARVEL_LATE_CLIP_DOWN,false)).events);
    assert(!s.waiting_for_collision_update);
    assert(!marvel_late_spawn_nested_tick(&s,at(680,744,0,-1,true,false,MARVEL_LATE_CLIP_DOWN,false)).events);
    c = marvel_late_spawn_nested_tick(&s,at(680,744,0,0,true,true,MARVEL_LATE_CLIP_DOWN,false));
    assert(c.events == MARVEL_LATE_FIRST_TOUCHDOWN && c.write_motion && c.play_clip &&
           c.clip == MARVEL_LATE_CLIP_LAND && c.velocity.x == 0 && c.acceleration.z == 0);
    assert(!marvel_late_spawn_outer_tick(&s,false).events);
    assert(!marvel_late_spawn_enter_combat(&s,true,true,true,true).events);
    assert(!marvel_late_spawn_nested_tick(&s,at(680,744,0,0,true,true,MARVEL_LATE_CLIP_DOWN,true)).events);
    assert(!marvel_late_spawn_nested_tick(&s,at(680,744,0,0,true,true,MARVEL_LATE_CLIP_LAND,false)).events);
    c = marvel_late_spawn_nested_tick(&s,at(680,744,0,0,true,true,MARVEL_LATE_CLIP_LAND,true));
    assert(c.events == MARVEL_LATE_FIRST_LAND_DONE && c.clip == MARVEL_LATE_CLIP_IDLE && c.acceleration.z == 800);
    assert(!marvel_late_spawn_enter_combat(&s,true,true,true,true).events);
    c = marvel_late_spawn_outer_tick(&s,false);
    assert(c.events == MARVEL_LATE_JUMP && !c.write_position && c.write_motion && c.disable_passive_motion);
    assert(near(c.velocity.x,-53.033f) && near(c.velocity.y,91.856f) && near(c.velocity.z,106.066f));
    assert(c.clip == MARVEL_LATE_CLIP_UP && c.max_speed.z == -1800);
    assert(!marvel_late_spawn_nested_tick(&s,at(680,744,0,c.velocity.z,true,true,c.clip,false)).events);
    c = marvel_late_spawn_nested_tick(&s,at(660,761,5,50,true,false,MARVEL_LATE_CLIP_UP,false));
    assert(c.play_clip && c.clip == MARVEL_LATE_CLIP_APEX);
    c = marvel_late_spawn_nested_tick(&s,at(660,761,5,-8,true,false,MARVEL_LATE_CLIP_APEX,true));
    assert(c.play_clip && c.clip == MARVEL_LATE_CLIP_DOWN);
    c = marvel_late_spawn_nested_tick(&s,at(665,770,0,0,true,true,MARVEL_LATE_CLIP_DOWN,false));
    assert(c.events == MARVEL_LATE_FINAL_TOUCHDOWN && c.clip == MARVEL_LATE_CLIP_LAND);
    assert(!marvel_late_spawn_outer_tick(&s,false).events);
    c = marvel_late_spawn_nested_tick(&s,at(665,770,0,0,true,true,MARVEL_LATE_CLIP_LAND,true));
    assert(c.events == MARVEL_LATE_FINAL_LAND_DONE);
    assert(!marvel_late_spawn_enter_combat(&s,true,true,true,true).events);
    assert(marvel_late_spawn_outer_tick(&s,false).events == MARVEL_LATE_PLAYFIELD_RESTORE);
    assert(!marvel_late_spawn_enter_combat(&s,true,true,true,false).events);
    assert(!marvel_late_spawn_enter_combat(&s,true,true,false,true).events);
    assert(!marvel_late_spawn_enter_combat(&s,true,false,true,true).events);
    assert(marvel_late_spawn_enter_combat(&s,true,true,true,true).events == MARVEL_LATE_ENTER_COMBAT);
    assert(!marvel_late_spawn_enter_combat(&s,true,true,true,true).events);
}

static void hops(void)
{
    MarvelLateSpawn s[2];
    const MarvelLateSpawnConfig cfg = config(MARVEL_LATE_HOP);
    const MarvelLateBody source[2] = {
        {{800,744,0},{0,0,0},true,true,MARVEL_LATE_CLIP_IDLE,false},
        {{816,792,0},{0,0,0},true,true,MARVEL_LATE_CLIP_IDLE,false}
    };
    for (unsigned i=0;i<2;i++) {
        MarvelLateCommand c;
        assert(marvel_late_spawn_init(&s[i],&cfg));
        assert(marvel_late_spawn_prepare(&s[i]).events == MARVEL_LATE_PLAYFIELD_OFF);
        c = marvel_late_spawn_start(&s[i],source[i],false);
        assert(c.events == MARVEL_LATE_JUMP && !c.write_position && c.write_motion);
        assert(near(c.velocity.x,-283.436f) && near(c.velocity.y,237.831f) && c.velocity.z == 0);
        assert(c.clip == MARVEL_LATE_CLIP_DOWN);
    }
    assert(!marvel_late_spawn_nested_tick(&s[0],source[0]).events); /* stale near-edge ground */
    assert(s[1].waiting_for_collision_update); /* independent actor */
    assert(!marvel_late_spawn_nested_tick(&s[1],source[1]).events);
    assert(!marvel_late_spawn_nested_tick(&s[1],at(811,796,0,0,true,false,MARVEL_LATE_CLIP_DOWN,false)).events);
    assert(!marvel_late_spawn_post_tick_rescue(&s[1],at(811,796,-.2f,-8,true,false,MARVEL_LATE_CLIP_DOWN,false),false).events);
    assert(!marvel_late_spawn_post_tick_rescue(&s[1],at(811,796,0,-8,true,false,MARVEL_LATE_CLIP_DOWN,false),true).events);
    assert(marvel_late_spawn_nested_tick(&s[1],at(811,796,0,0,true,true,MARVEL_LATE_CLIP_DOWN,false)).events
           == MARVEL_LATE_FINAL_TOUCHDOWN);
    assert(s[0].phase == MARVEL_LATE_JUMP_FALL);
    const MarvelLateCommand r = marvel_late_spawn_post_tick_rescue(&s[0],
        at(795,748,-.2f,-8,true,false,MARVEL_LATE_CLIP_DOWN,false),true);
    assert(r.events == (MARVEL_LATE_FINAL_TOUCHDOWN | MARVEL_LATE_RESCUE));
    assert(r.write_position && r.position.x == 795 && r.position.y == 748 && r.position.z == 0);
}

static void floor_hook(void)
{
    MarvelLateFloor f = marvel_late_spawn_floor(false,0,-.2f,0,-8,true,false);
    assert(!f.set_collision_z && !f.set_body_z);
    f = marvel_late_spawn_floor(true,0,0,0,5,true,false);
    assert(!f.set_collision_z && !f.set_body_z);
    f = marvel_late_spawn_floor(true,0,0,0,0,false,false);
    assert(!f.set_collision_z && !f.set_body_z);
    f = marvel_late_spawn_floor(true,0,0,0,0,false,true);
    assert(f.set_collision_z && f.collision_z == -.001f && !f.set_body_z);
    f = marvel_late_spawn_floor(true,4,3.9f,6,-8,true,false);
    assert(f.set_collision_z && f.set_body_z && f.collision_z == 3.9f && f.body_z == 4);
    f = marvel_late_spawn_floor(true,32767,1,-.2f,-8,true,false);
    assert(f.set_collision_z && f.set_body_z && f.collision_z == -.2f && f.body_z == 0);
    f = marvel_late_spawn_floor(true,0,.1f,.2f,-8,true,false);
    assert(!f.set_collision_z && !f.set_body_z);
}

int main(void)
{
    bounce_route();
    hops();
    floor_hook();
    puts("PASS: authored bounce/Hopin parameters, two ordered Land stages vs one, combat gates, separate floor/rescue and instance ownership");
    return 0;
}
