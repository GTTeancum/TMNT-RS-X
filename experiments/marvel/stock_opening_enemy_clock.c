#include "stock_opening_enemy_clock.h"
#include <math.h>

static bool valid(MarvelStockOpeningEnemyClock *s,float dt)
{
    return s&&s->base&&s->nested_spawn&&s->nested_callback&&isfinite(dt)&&dt>=0.0f&&
           (s->melee_count==0||s->melee_clocks);
}
bool marvel_stock_opening_enemy_pre(MarvelStockOpeningEnemyClock *s,float dt)
{
    if (!valid(s,dt)||!marvel_stock_character_pre(s->base,dt)) return false;
    marvel_stock_fsm_pre_tick(s->nested_spawn);
    return true;
}
bool marvel_stock_opening_enemy_tick(MarvelStockOpeningEnemyClock *s,const MarvelStockOpeningEnemyOps *o,float dt)
{
    MarvelStockOpeningEnemyLive v={0};
    if (!valid(s,dt)||!o||!o->read||!o->release_deferred_ring||!o->refresh_death_tint||
        !o->kill_outside_camera||!o->publish_counter_state_latches||!o->clear_camera_owner||
        !o->read(s->actor,&v)||!v.known_grounded_bug||v.ranged_or_proximity_subtype)
        return false;
    if (s->seek_failure>0.0f) s->seek_failure-=dt;
    if (s->next_attack_check>0.0f) s->next_attack_check-=dt;
    for (size_t i=0;i<s->melee_count;++i) {
        MarvelStockEnemyAttackClock *a=&s->melee_clocks[i];
        if (a->cooldown>0.0f) a->cooldown-=dt;
        else a->priority_age+=dt; /* not incremented on the crossing tick */
    }
    if (!o->release_deferred_ring(s->actor)||!marvel_stock_character_tick(s->base,dt)||
        !marvel_stock_fsm_tick(s->nested_spawn,s->nested_callback,s->nested_owner,dt)||
        !o->read(s->actor,&v)||!v.known_grounded_bug||v.ranged_or_proximity_subtype)
        return false;
    if (v.dead&&v.darken_on_death&&!o->refresh_death_tint(s->actor)) return false;

    if (v.authority) {
        if (v.can_process_attack_cooldown) {
            s->attack_cooldown-=dt;
            s->quick_ranged_check-=dt;
        }
        if (v.spawn_done_or_missing) s->switch_flying_target-=dt;
        s->flying_recovery-=dt;
        /* Source only kills when body camera collision is active, outside
         * left/right with failed visibility, not merely off screen. */
        if (v.has_body&&v.body_enabled&&s->base->body&&(s->base->body->mask&MARVEL_BODY_CAMERA)&&
            !v.visible&&!v.ko_state&&v.scene_screen_valid&&
            (v.world_x>(float)v.screen_right||v.world_x<(float)v.screen_left)) {
            if (!o->kill_outside_camera(s->actor)||!o->read(s->actor,&v)) return false;
        }
        if (s->has_roam_during_attack) s->roam_during_attack-=dt;
        if (s->movement_cooldown>0.0f) s->movement_cooldown-=dt;
        if (!v.ko) {
            s->reaction_cooldown-=dt;
            s->block_check-=dt;
            if (v.can_tick_grudge) s->grudge_remember-=dt;
            if (!o->publish_counter_state_latches(s->actor)) return false;
        }
    }
    if (!o->read(s->actor,&v)) return false;
    if (v.dead&&v.has_block_owner&&v.block_owner_done) {
        if (!s->base->body) return false;
        s->base->body->mask&=~(unsigned)MARVEL_BODY_CAMERA;
        if (!o->clear_camera_owner(s->actor)) return false;
    }
    return true;
}
bool marvel_stock_opening_enemy_post(MarvelStockOpeningEnemyClock *s,const MarvelStockOpeningEnemyOps *o,float dt)
{
    return valid(s,dt)&&o&&o->do_grab_check&&marvel_stock_character_post(s->base,dt)&&
           marvel_stock_fsm_post_tick(s->nested_spawn,s->nested_callback,s->nested_owner,dt)&&
           o->do_grab_check(s->actor);
}
