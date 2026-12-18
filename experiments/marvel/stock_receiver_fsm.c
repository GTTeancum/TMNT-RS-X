#include "stock_receiver_fsm.h"
#include <math.h>

enum { BUG_HURT=11, BUG_FALL=13, BUG_GETUP=14, BUG_KO=15, PROP_PREDEATH=2, PROP_DEATH=3 };
static bool run(MarvelStockReceiverFsm *s,MarvelReceiverFsmEffect op,int x,float seconds)
{
    return s->ops.effect&&s->ops.effect(s->ops.ctx,op,x,seconds);
}
static bool read(MarvelStockReceiverFsm *s,MarvelReceiverFsmView *v)
{
    return s&&s->fsm&&s->body&&s->motion&&s->local_timer&&s->ops.read&&
           s->ops.read(s->ops.ctx,v)&&v->supported&&v->authority&&v->has_body;
}
static bool change(MarvelStockReceiverFsm *s,int to)
{
    return to>=0&&to<s->fsm->count&&marvel_stock_fsm_change(s->fsm,marvel_stock_receiver_fsm_invoke,s,to);
}
static bool draw_recover(MarvelStockReceiverFsm *s,MarvelReceiverFsmView v)
{
    if (!s->flying_recover_timer||!s->global_rng||s->global_rng->next>624||
        !isfinite(v.flying_recovery_min)||!isfinite(v.flying_recovery_max)) return false;
    *s->flying_recover_timer=marvel_game_rng_range_f32(s->global_rng,v.flying_recovery_min,v.flying_recovery_max);
    return true;
}
static bool predeath_tick(MarvelStockReceiverFsm *s,float dt,bool *ready)
{
    return s->ops.update_predeath&&s->ops.update_predeath(s->ops.ctx,dt,ready);
}
static bool hurt(MarvelStockReceiverFsm *s,MarvelStockFsmEvent e,float dt,MarvelReceiverFsmView v)
{
    if (e==MARVEL_FSM_ENTER) {
        if (!isfinite(v.gravity_cap)) return false;
        s->body->speed=(MarvelRingPoint){0};
        s->body->max_speed=(MarvelRingPoint){0,0,v.gravity_cap};
        if (!run(s,MARVEL_RF_PLAY_HITSTUN,v.flying,0)||!run(s,MARVEL_RF_START_NORMAL,0,0)||
            !read(s,&v)) return false;
        if (v.face_instigator_on_hit&&!run(s,MARVEL_RF_FACE_NORMAL_INSTIGATOR,0,0)) return false;
        if (!read(s,&v)||!isfinite(v.hurt_duration)) return false;
        *s->local_timer=v.hurt_duration;
    } else if (e==MARVEL_FSM_TICK) {
        if (!run(s,MARVEL_RF_UPDATE_NORMAL,0,dt)||!read(s,&v)) return false;
        if (!v.frozen) {
            *s->local_timer-=dt;
            if (*s->local_timer<=0.0f) return run(s,MARVEL_RF_ENEMY_FINISH_HURT,0,0);
        }
    } else if (e==MARVEL_FSM_EXIT) return run(s,MARVEL_RF_STOP_NORMAL,0,0);
    return true;
}
static bool fall(MarvelStockReceiverFsm *s,MarvelStockFsmEvent e,float dt,MarvelReceiverFsmView v)
{
    if (e==MARVEL_FSM_ENTER) {
        if (!run(s,MARVEL_RF_IGNORE_REPLICATED_SPEED,v.is_flying_type,0)||
            !run(s,MARVEL_RF_DEFER_RING_RELEASE,0,0)||!run(s,MARVEL_RF_CLEAR_FLYING,0,0)||
            !run(s,MARVEL_RF_START_KNOCKDOWN,0,0)||!read(s,&v))
            return false;
        if (v.current_result_exists&&v.current_result_fresh_death&&!run(s,MARVEL_RF_START_PREDEATH,0,0))
            return false;
        if (!run(s,MARVEL_RF_WAIT_FOR_COLLISION,1,0)||!read(s,&v)) return false;
        if (v.is_ko&&!run(s,MARVEL_RF_DISABLE_CAMERA_BOTTOM,0,0)) return false;
        if (!run(s,MARVEL_RF_SUGGEST_KNOCKDOWN_REPLICATION,0,0)) return false;
        *s->local_timer=5.0f;
        return true; /* no unconditional ascending animation here */
    }
    if (e==MARVEL_FSM_EXIT) {
        if (!run(s,MARVEL_RF_IGNORE_REPLICATED_SPEED,0,0)||!read(s,&v)) return false;
        if (v.dead) {
            if (!run(s,MARVEL_RF_END_PREDEATH,0,0)||!read(s,&v)) return false;
            if (v.deactivate_on_death&&!run(s,MARVEL_RF_CLEAR_ACTIVE_IN_WAVE,0,0)) return false;
        }
        if (!run(s,MARVEL_RF_CLEAR_FORCE_TARGET,0,0)||!read(s,&v)) return false;
        if (s->fsm->next==BUG_FALL&&v.current_result_exists&&v.pending_result_exists&&
            v.current_instigator!=v.pending_instigator&&
            !run(s,MARVEL_RF_SET_PREVIOUS_INSTIGATOR_FORCE_TARGET,0,0)) return false;
        return run(s,MARVEL_RF_STOP_KNOCKDOWN,0,0)&&read(s,&v)&&draw_recover(s,v);
    }
    if (e==MARVEL_FSM_POST_TICK) return run(s,MARVEL_RF_POST_KNOCKDOWN,0,dt);
    if (e!=MARVEL_FSM_TICK) return true;
    if (v.predeath_timer_present&&v.predeath_timer_expired&&
        !run(s,MARVEL_RF_REQUEST_DESPAWN,0,0)) return false;
    bool ignored;
    if (!predeath_tick(s,dt,&ignored)||!run(s,MARVEL_RF_UPDATE_KNOCKDOWN,0,dt)||!read(s,&v))
        return false;
    if (!v.hit_reaction_started) return true;
    if (v.wait_for_collision) return run(s,MARVEL_RF_WAIT_FOR_COLLISION,0,0);
    const bool cap_floor=!v.knockdown_paused&&!v.on_ground&&s->body->max_speed.z==0.0f&&
                         s->body->floor_height==v.world_z;
    if ((v.on_ground||cap_floor)&&!v.frozen) {
        if (v.ongoing_burn) return false; /* actual burn detonation path is not in this scope */
        if (v.can_bounce&&v.should_bounce) {
            if (!run(s,MARVEL_RF_START_BOUNCE,!v.large_bounce_finished,0)||
                !run(s,MARVEL_RF_WAIT_FOR_COLLISION,1,0)||!read(s,&v)) return false;
            if (!v.live_clip_is_bounce&&!run(s,MARVEL_RF_PLAY_BOUNCE,0,0)) return false;
        } else if (v.is_ko) return change(s,BUG_KO);
        else return run(s,MARVEL_RF_FORCE_REPLICATION,0,0)&&change(s,BUG_GETUP);
    } else if (!v.large_bounce_finished&&!v.on_ground&&!v.should_bounce&&s->body->speed.z<=0.0f&&
               v.current_result_exists&&v.current_damage_bounce_factor>1.0f) {
        if (!run(s,MARVEL_RF_MARK_LARGE_BOUNCE_FINISHED,0,0)||!read(s,&v)) return false;
        if (!v.live_clip_is_descending&&!run(s,MARVEL_RF_PLAY_DESCEND,0,0)) return false;
    } else if (s->body->speed.z<=0.0f&&v.live_clip_is_ascending&&v.ascending_differs_from_descending&&
               !run(s,MARVEL_RF_PLAY_DESCEND,0,0)) return false;
    *s->local_timer-=dt;
    return *s->local_timer>0.0f||run(s,MARVEL_RF_REQUEST_DESPAWN,0,0); /* not KO */
}
static bool getup(MarvelStockReceiverFsm *s,MarvelStockFsmEvent e,float dt,MarvelReceiverFsmView v)
{
    if (e==MARVEL_FSM_ENTER) {
        if (!isfinite(v.gravity_accel)||!isfinite(v.gravity_cap)) return false;
        s->body->speed=(MarvelRingPoint){0};
        s->body->acceleration=(MarvelRingPoint){0,0,v.gravity_accel};
        s->body->max_speed=(MarvelRingPoint){0,0,v.gravity_cap};
        if (!run(s,MARVEL_RF_PLAY_DOWN,0,0)||!read(s,&v)||!isfinite(v.getup_delay))
            return false;
        *s->local_timer=v.getup_delay;
    } else if (e==MARVEL_FSM_TICK) {
        if (*s->local_timer>0.0f) {
            *s->local_timer-=dt;
            if (*s->local_timer<=0.0f) {
                if (v.getup_art_valid) return run(s,MARVEL_RF_PLAY_GETUP,0,0);
                return run(s,MARVEL_RF_ENEMY_FINISH_HURT,0,0);
            }
        } else if (v.clip_finished||v.getup_delay<=0.0f)
            return run(s,MARVEL_RF_ENEMY_FINISH_HURT,0,0);
    } else if (e==MARVEL_FSM_EXIT) return draw_recover(s,v);
    return true;
}

static bool ko(MarvelStockReceiverFsm *s,MarvelStockFsmEvent e,float dt,MarvelReceiverFsmView v)
{
    if (e==MARVEL_FSM_ENTER) {
        if (v.death_explosion_armed) return false; /* ordinary, nonexplosive Bug */
        if (!run(s,MARVEL_RF_DEFER_RING_RELEASE,0,0)||
            !run(s,MARVEL_RF_SEND_76,0,0)|| /* null, urgent=true, immediate=true, before Die */
            !run(s,MARVEL_RF_DIE,0,0)||!read(s,&v)) return false;
        if (v.deactivate_on_death&&!run(s,MARVEL_RF_CLEAR_ACTIVE_IN_WAVE,0,0)) return false;
        if (!run(s,MARVEL_RF_START_DEATH,0,0)||!run(s,MARVEL_RF_PLAY_DEATH_FX,0,0)||
            !run(s,MARVEL_RF_DROP_PICKUP,0,0)||!run(s,MARVEL_RF_CLEAR_CAMERA_MASK,0,0)) return false;
        s->body->acceleration.x=s->body->acceleration.y=0.0f;
        s->body->speed.x=s->body->speed.y=0.0f;
        s->body->max_speed.x=s->body->max_speed.y=0.0f;
        if (s->body->speed.z>0.0f) s->body->speed.z=0.0f;
        if (s->body->max_speed.z>0.0f) s->body->max_speed.z=0.0f;
        s->body->has_decel_override=false;
        s->motion->factor=1.0f;
        if (!read(s,&v)||(v.is_ko&&!run(s,MARVEL_RF_DISABLE_CAMERA_BOTTOM,0,0))||
            !run(s,MARVEL_RF_PLAY_KO_ART,0,0)) return false;
        *s->local_timer=0.0f;
        s->started_death_blink=false;
    } else if (e==MARVEL_FSM_TICK) {
        if (!v.despawn_on_death||(!s->started_death_blink&&!v.clip_finished)) return true;
        if (!s->started_death_blink) {
            if (!run(s,MARVEL_RF_STOP_ART,0,0)||!read(s,&v)) return false;
            s->started_death_blink=true;
        }
        if (v.death_explosion_armed||!isfinite(v.death_blink_interval)||
            v.death_blink_interval<=0.0f||!isfinite(v.death_blink_duration)) return false;
        const double interval=(double)v.death_blink_interval;
        if (!run(s,MARVEL_RF_SET_VISIBLE,fmod((double)*s->local_timer,2.0*interval)<interval,0))
            return false;
        *s->local_timer+=dt;
        if (*s->local_timer<=v.death_blink_duration) return true;
        if (!run(s,MARVEL_RF_SET_VISIBLE,0,0)||!read(s,&v)) return false;
        if (v.death_fx_active) return true;
        return run(s,MARVEL_RF_STOP_BODY_ATTACK,0,0)&&run(s,MARVEL_RF_DISABLE_OWN_DAMAGE,0,0)&&
               run(s,MARVEL_RF_REQUEST_DESPAWN,0,0);
    } else if (e==MARVEL_FSM_EXIT)
        return run(s,MARVEL_RF_STOP_BODY_ATTACK,0,0)&&run(s,MARVEL_RF_END_DEATH,0,0)&&
               run(s,MARVEL_RF_CLEAR_DEATH_EXPLOSION_ARMED,0,0);
    return true;
}

static bool prop_phase(MarvelStockReceiverFsm *s,int phase)
{
    return run(s,MARVEL_RF_PROP_PICKUP_ACTION,phase,0)&&
           run(s,MARVEL_RF_PROP_DEATH_ATTACK_1,phase,0)&&
           run(s,MARVEL_RF_PROP_DEATH_ATTACK_2,phase,0)&&
           run(s,MARVEL_RF_PROP_SHADOW_ACTION,phase,0);
}

static bool prop_predeath(MarvelStockReceiverFsm *s,MarvelStockFsmEvent e,float dt,MarvelReceiverFsmView v)
{
    if (e==MARVEL_FSM_ENTER) {
        if (!run(s,MARVEL_RF_SET_CAN_BE_HURT,0,0)||
            (v.prop_predeath_art_exists&&!run(s,MARVEL_RF_PLAY_PREDEATH_ART,0,0))||
            !run(s,MARVEL_RF_START_NORMAL,0,0)||!read(s,&v)) return false;
        if (v.prop_face_hit&&v.current_result_exists&&v.actual_hit_sign&&
            !run(s,MARVEL_RF_FACE_PROP_HIT,v.actual_hit_sign<0,0)) return false;
        if (!run(s,MARVEL_RF_START_PREDEATH,0,0)||!run(s,MARVEL_RF_CAPTURE_PROP_INSTIGATOR,0,0)||
            !prop_phase(s,1)) return false; /* actual phase-1 pickup can dispatch #11 inline */
        *s->local_timer=0.0f;
    } else if (e==MARVEL_FSM_TICK) {
        if (!run(s,MARVEL_RF_UPDATE_NORMAL,0,dt)||!read(s,&v)) return false;
        if (v.frozen) return true;
        *s->local_timer+=dt;
        bool can_exit=false;
        if (!predeath_tick(s,dt,&can_exit)) return false;
        if (!can_exit) return true;
        if (!read(s,&v)||!isfinite(v.prop_predeath_art_seconds)) return false;
        if (v.prop_predeath_art_seconds<=0.0f ? !v.prop_predeath_art_valid||v.clip_finished
                                             : *s->local_timer>=v.prop_predeath_art_seconds)
            return v.prop_despawn_at_predeath?run(s,MARVEL_RF_REQUEST_DESPAWN,0,0):change(s,PROP_DEATH);
    } else if (e==MARVEL_FSM_EXIT)
        return run(s,MARVEL_RF_STOP_NORMAL,0,0)&&run(s,MARVEL_RF_END_PREDEATH,0,0)&&
               run(s,MARVEL_RF_SET_CAN_BE_HURT,1,0);
    return true;
}

static bool prop_death(MarvelStockReceiverFsm *s,MarvelStockFsmEvent e,MarvelReceiverFsmView v)
{
    /* Garbage_002's profile: no death clip, impulse or color flash. In
     * particular, the source reaches death audio and #46 AFTER requesting
     * Despawn; owner must retain backing actor through this synchronous call. */
    if (e==MARVEL_FSM_ENTER) {
        if (!v.prop_despawn_at_death||v.prop_death_art_exists||v.prop_death_has_impulse||
            v.prop_death_has_color) return false;
        if (!prop_phase(s,2)||!run(s,MARVEL_RF_PLAY_DEATH_FX,0,0)||
            !run(s,MARVEL_RF_SET_CAN_BE_HURT,0,0)||!run(s,MARVEL_RF_REQUEST_DESPAWN,0,0))
            return false;
        *s->local_timer=0.0f;
        s->started_death_blink=false;
        return run(s,MARVEL_RF_PROP_CLEAR_COLOR_TIMER,0,0)&&
               run(s,MARVEL_RF_PROP_DEATH_AUDIO,0,0)&&run(s,MARVEL_RF_PROP_SEND_46,0,0);
    }
    if (e==MARVEL_FSM_EXIT)
        return run(s,MARVEL_RF_END_DEATH,0,0)&&run(s,MARVEL_RF_SET_CAN_BE_HURT,1,0);
    /* Scope does not own the actual removal; any later Tick after the
     * supported empty-animation Death/Despawn route is not approximated. */
    return e!=MARVEL_FSM_TICK;
}

bool marvel_stock_receiver_fsm_invoke(void *opaque,int state,MarvelStockFsmEvent event,float dt)
{
    MarvelStockReceiverFsm *s=opaque;
    if (!s||!isfinite(dt)||dt<0.0f) return false;
    const bool bug=s->kind==MARVEL_RECEIVER_FSM_BUG;
    const bool prop=s->kind==MARVEL_RECEIVER_FSM_GARBAGE;
    if (!bug&&!prop) return false;
    const bool owns=(bug&&(state==BUG_HURT||state==BUG_FALL||state==BUG_GETUP||state==BUG_KO))||
                    (prop&&(state==PROP_PREDEATH||state==PROP_DEATH||(state==1&&event==MARVEL_FSM_EXIT)));
    if (!owns)
        return s->ops.other_native_state&&s->ops.other_native_state(s->ops.ctx,state,event,dt);
    MarvelReceiverFsmView v={0};
    if (!read(s,&v)) return false;
    if (bug) {
        switch (state) {
        case BUG_HURT: return hurt(s,event,dt,v);
        case BUG_FALL: return fall(s,event,dt,v);
        case BUG_GETUP: return getup(s,event,dt,v);
        case BUG_KO: return ko(s,event,dt,v);
        default: return false;
        }
    }
    if (state==1) return run(s,MARVEL_RF_SET_CAN_BE_HURT,1,0);
    if (state==PROP_PREDEATH) return prop_predeath(s,event,dt,v);
    return prop_death(s,event,v);
}

bool marvel_stock_receiver_fsm_change_incoming(MarvelStockReceiverFsm *s,unsigned destination,uintptr_t result,
                                                 const MarvelOrdinaryHitResult *hit)
{
    MarvelReceiverFsmView v={0};
    if (!hit||!result||!read(s,&v)||s->kind!=MARVEL_RECEIVER_FSM_BUG||
        !v.pending_result_exists||v.pending_result!=result) return false;
    if (destination==BUG_HURT&&hit->kind!=MARVEL_HIT_NORMAL) return false;
    if (destination==BUG_FALL&&hit->kind!=MARVEL_HIT_NORMAL&&hit->kind!=MARVEL_HIT_KNOCKDOWN)
        return false;
    if (destination==BUG_KO&&(hit->kind!=MARVEL_HIT_KNOCKDOWN||!v.is_ko||v.death_explosion_armed))
        return false;
    return (destination==BUG_HURT||destination==BUG_FALL||destination==BUG_KO)&&
           change(s,(int)destination);
}

bool marvel_stock_receiver_fsm_garbage_result(MarvelStockReceiverFsm *s,uintptr_t result,
                                               const MarvelOrdinaryHitResult *hit)
{
    MarvelReceiverFsmView v={0};
    if (!hit||!result||!read(s,&v)||s->kind!=MARVEL_RECEIVER_FSM_GARBAGE||
        !v.pending_result_exists||v.pending_result!=result||!s->ops.prop_processed_sounds)
        return false;
    if (hit->kind==MARVEL_HIT_NORMAL||hit->kind==MARVEL_HIT_KNOCKDOWN) {
        if (v.dead) {
            if (!run(s,MARVEL_RF_STORE_CURRENT_HIT,0,0)||!change(s,PROP_PREDEATH)) return false;
        } else {
            if (!run(s,MARVEL_RF_START_NORMAL,1,0)||!read(s,&v)) return false;
            if (v.prop_flash&&!run(s,MARVEL_RF_PROP_HURT_FLASH,0,0)) return false;
            if (!read(s,&v)) return false;
            if (v.prop_shake&&!run(s,MARVEL_RF_PROP_HURT_SHAKE,0,0)) return false;
            if (!run(s,MARVEL_RF_STOP_NORMAL,1,0)) return false;
        }
    }
    return s->ops.prop_processed_sounds(s->ops.ctx,result);
}
