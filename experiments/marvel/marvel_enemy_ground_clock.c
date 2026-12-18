#include "marvel_enemy_ground_clock.h"

MarvelEnemyGroundClockResult marvel_enemy_ground_clock_update(
    const MarvelEnemyGroundClockOps *o,const void *actor,float *clock,float dt)
{
    bool b;
    if(!o||!actor||!clock||!o->owns_tick||!o->owns_tick(o->ctx,actor,clock)||
       !o->has_body||!o->has_body(o->ctx,actor,&b)) return MARVEL_ENEMY_GROUND_CLOCK_UNAVAILABLE;
    if(!b) return MARVEL_ENEMY_GROUND_CLOCK_UNCHANGED;
    if(!o->displacement_enabled||!o->displacement_enabled(o->ctx,actor,&b))
        return MARVEL_ENEMY_GROUND_CLOCK_UNAVAILABLE;
    if(!b) return MARVEL_ENEMY_GROUND_CLOCK_UNCHANGED;
    if(!o->has_scene||!o->has_scene(o->ctx,actor,&b))
        return MARVEL_ENEMY_GROUND_CLOCK_UNAVAILABLE;
    if(!b) return MARVEL_ENEMY_GROUND_CLOCK_UNCHANGED;

    float y,z;
    if(!o->is_3d||!o->playfield_correction_yz||!o->is_3d(o->ctx,actor,&b)||
       !o->playfield_correction_yz(o->ctx,actor,&y,&z))
        return MARVEL_ENEMY_GROUND_CLOCK_UNAVAILABLE;
    bool grounded=false;
    if((b?z:y)<0.0f){
        if(!o->fall_thru||!o->fall_thru(o->ctx,actor,&b))
            return MARVEL_ENEMY_GROUND_CLOCK_UNAVAILABLE;
        if(!b&&(!o->going_towards_floor||!o->going_towards_floor(o->ctx,actor,&grounded)))
            return MARVEL_ENEMY_GROUND_CLOCK_UNAVAILABLE;
    }
    *clock=grounded ? 0.0f : *clock+dt;
    return MARVEL_ENEMY_GROUND_CLOCK_UPDATED;
}
