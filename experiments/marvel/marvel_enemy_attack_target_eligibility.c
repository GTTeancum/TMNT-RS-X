#include "marvel_enemy_attack_target_eligibility.h"

bool marvel_enemy_attack_base_ground(float time_off_ground,bool has_scene,
    bool has_body,bool displacement_enabled,bool is_3d,float speed_y,float speed_z)
{
    if(!(time_off_ground<=0.03f)) return false;
    if(!has_scene||!has_body||!displacement_enabled) return true;
    return (is_3d?speed_z:-speed_y)<=0.0f;
}

MarvelEnemyTargetEligibility marvel_enemy_attack_target_eligibility(
    const MarvelEnemyTargetOps *o,const MarvelEnemyTargetSettings *s,
    const void *attacker,const void *target,bool needs_depth_check)
{
    float hp;
    if(!o||!s||!attacker||!o->hp_ratio||
       !o->hp_ratio(o->ctx,attacker,&hp)) return MARVEL_ENEMY_TARGET_UNAVAILABLE;
    if(!(hp>=s->hp_min&&hp<=s->hp_max)) return MARVEL_ENEMY_TARGET_HP;
    /* Counterintuitive source gate: no slot requirement skips all further
     * target/physical conditions; with it, source tests target nonnull. */
    if(!s->require_combat_slot) return MARVEL_ENEMY_TARGET_OK;
    if(!target) return MARVEL_ENEMY_TARGET_MISSING;
    MarvelEnemyEligibilityPosition a,b;
    if(needs_depth_check){
        if(!o->position||!o->position(o->ctx,target,&b)||
           !o->position(o->ctx,attacker,&a)) return MARVEL_ENEMY_TARGET_UNAVAILABLE;
        const float depth=b.y-a.y;
        if(!(depth>=s->depth_min&&depth<=s->depth_max)) return MARVEL_ENEMY_TARGET_DEPTH;
    }
    if(s->category==4&&s->has_limited_reach_projectile){
        if(!o->position||!o->position(o->ctx,attacker,&a)||
           !o->position(o->ctx,target,&b)) return MARVEL_ENEMY_TARGET_UNAVAILABLE;
        const float dx=a.x-b.x,dy=a.y-b.y;
        const float distance_squared=dx*dx+dy*dy;
        if(distance_squared<s->minimum_distance_squared)
            return MARVEL_ENEMY_TARGET_PROJECTILE_RANGE;
    }
    bool grounded,flying;
    if(s->require_flight){
        if(!o->flying||!o->flying(o->ctx,attacker,&flying))
            return MARVEL_ENEMY_TARGET_UNAVAILABLE;
        if(!flying) return MARVEL_ENEMY_TARGET_FLIGHT;
    }
    if(s->require_ground){
        if(!o->grounded||!o->grounded(o->ctx,attacker,&grounded))
            return MARVEL_ENEMY_TARGET_UNAVAILABLE;
        if(!grounded) return MARVEL_ENEMY_TARGET_GROUND;
        if(!o->flying||!o->flying(o->ctx,attacker,&flying))
            return MARVEL_ENEMY_TARGET_UNAVAILABLE;
        if(flying) return MARVEL_ENEMY_TARGET_GROUND;
    }
    if(s->direction==14) return MARVEL_ENEMY_TARGET_OK;
    float floor_offset;
    if(!o->position||!o->position(o->ctx,target,&b)||
       !o->position(o->ctx,attacker,&a)||!o->flight_floor_offset||
       !o->flight_floor_offset(o->ctx,&floor_offset)) return MARVEL_ENEMY_TARGET_UNAVAILABLE;
    const float dz=b.z-a.z,threshold=floor_offset*0.5f;
    if(dz>threshold) return s->direction_up?MARVEL_ENEMY_TARGET_OK:MARVEL_ENEMY_TARGET_DIRECTION_UP;
    if(dz< -threshold) return s->direction_down?MARVEL_ENEMY_TARGET_OK:MARVEL_ENEMY_TARGET_DIRECTION_DOWN;
    return s->direction_straight?MARVEL_ENEMY_TARGET_OK:MARVEL_ENEMY_TARGET_DIRECTION_STRAIGHT;
}
