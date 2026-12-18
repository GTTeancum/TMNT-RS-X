#include "marvel_trooper_shield_charge.h"

MarvelTrooperShieldDecision marvel_trooper_shield_charge_collided(
    const MarvelTrooperShieldChargeOps *o,MarvelTrooperShieldActor *actor)
{
    if(!o||!actor||!o->is_bound_trooper_shield||
       !o->is_bound_trooper_shield(o->ctx,actor)||
       !o->stop_charging_on_playfield_collision)
        return MARVEL_TROOPER_SHIELD_UNAVAILABLE;
    if(!o->stop_charging_on_playfield_collision(o->ctx,actor))
        return MARVEL_TROOPER_SHIELD_NO;
    if(!o->body_playfield_hit_x||!o->body_playfield_hit_y||
       !o->body_camera_collision_x)
        return MARVEL_TROOPER_SHIELD_UNAVAILABLE;
    return o->body_playfield_hit_x(o->ctx,actor)||
           o->body_playfield_hit_y(o->ctx,actor)||
           o->body_camera_collision_x(o->ctx,actor)!=0.0f
        ? MARVEL_TROOPER_SHIELD_YES : MARVEL_TROOPER_SHIELD_NO;
}

MarvelTrooperShieldDecision marvel_trooper_shield_charge_after_base_tick(
    const MarvelTrooperShieldChargeOps *o,MarvelTrooperShieldActor *actor)
{
    if(!o||!actor||!o->is_bound_trooper_shield||
       !o->is_bound_trooper_shield(o->ctx,actor)||!o->has_authority||
       !o->charge_entered_screen||!o->visible_on_screen||
       !o->local_timer||!o->despawn)
        return MARVEL_TROOPER_SHIELD_UNAVAILABLE;
    if(!o->has_authority(o->ctx,actor)||
       !o->charge_entered_screen(o->ctx,actor)||
       o->visible_on_screen(o->ctx,actor)||
       !(o->local_timer(o->ctx,actor)<=0.0f))
        return MARVEL_TROOPER_SHIELD_NO;
    return o->despawn(o->ctx,actor) ? MARVEL_TROOPER_SHIELD_YES :
                                    MARVEL_TROOPER_SHIELD_UNAVAILABLE;
}
