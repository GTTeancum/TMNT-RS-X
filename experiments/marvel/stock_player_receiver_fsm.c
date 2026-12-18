#include "stock_player_receiver_fsm.h"

#include <math.h>

enum { PLAYER_IDLE=5,PLAYER_HURT=28,PLAYER_FALL=30,PLAYER_GETUP=33,PLAYER_KO=38,PLAYER_SWAPOUT=40 };

static bool read(MarvelStockPlayerReceiverFsm *s,MarvelPlayerReceiverView *v)
{
    return s&&s->fsm&&s->body&&s->local_timer&&s->ops.read&&s->ops.read(s->ops.ctx,v)&&
           v->supported&&v->has_body&&v->has_authority;
}
static bool effect(MarvelStockPlayerReceiverFsm *s,MarvelPlayerReceiverEffect e,int arg,float dt)
{
    return s->ops.effect&&s->ops.effect(s->ops.ctx,e,arg,dt);
}
static bool query(MarvelStockPlayerReceiverFsm *s,MarvelPlayerReceiverQuery q,int arg,float dt,bool *answer)
{
    return s->ops.query&&s->ops.query(s->ops.ctx,q,arg,dt,answer);
}
static bool change(MarvelStockPlayerReceiverFsm *s,int state)
{
    return state>=0&&state<s->fsm->count&&
           marvel_stock_fsm_change(s->fsm,marvel_stock_player_receiver_invoke,s,state);
}
static bool sprint(MarvelStockPlayerReceiverFsm *s,MarvelPlayerReceiverView *v,float dt,bool *has_dir)
{
    if (!effect(s,MARVEL_PR_SPRINT_START,0,0)||!read(s,v)) return false;
    *has_dir=v->has_input_direction; /* retain the same pre-Update input sample */
    return effect(s,MARVEL_PR_SPRINT_UPDATE,*has_dir,dt)&&read(s,v);
}
static bool walk_stop(MarvelStockPlayerReceiverFsm *s,MarvelPlayerReceiverView v)
{
    if (v.flying) {
        if (!isfinite(v.walk_acceleration)) return false;
        s->body->acceleration=(MarvelRingPoint){v.walk_acceleration,v.walk_acceleration,0};
        s->body->speed.z=0.0f;
        s->body->max_speed=(MarvelRingPoint){0};
    } else {
        if (!isfinite(v.gravity_acceleration)||!isfinite(v.gravity_cap)) return false;
        s->body->acceleration=(MarvelRingPoint){0,0,v.gravity_acceleration};
        s->body->speed=(MarvelRingPoint){0};
        s->body->max_speed=(MarvelRingPoint){0,0,v.gravity_cap};
    }
    return true;
}
static bool hurt(MarvelStockPlayerReceiverFsm *s,MarvelStockFsmEvent e,float dt,MarvelPlayerReceiverView v)
{
    if (e==MARVEL_FSM_ENTER) {
        if (!walk_stop(s,v)||!effect(s,MARVEL_PR_START_NORMAL,0,0)||
            !effect(s,MARVEL_PR_CLEAR_HURT_BUFFER,4,0)||!read(s,&v))
            return false;
        if (s->fsm->previous==31)
            return effect(s,MARVEL_PR_FACE_HIT_INSTIGATOR,0,0); /* Face(null) also called */
        if (!v.current_result_exists||!v.instigator_exists) return true;
        if (v.instigator_is_projectile) return false; /* owner/range branch out of bounded Bug scope */
        if (v.instigator_is_bug&&(!effect(s,MARVEL_PR_TARGET_BUG_FOR_SWAP,0,0)||!read(s,&v)))
            return false;
        if (!isfinite(v.hurt_duration)) return false;
        *s->local_timer=v.hurt_duration;
        /* Literal Hitstun, PlayAnimation(name,false,1f); function name
         * PlayRandomHitstunAnim does not consume a random sample. */
        if (!effect(s,MARVEL_PR_PLAY_HITSTUN,0,0)||!read(s,&v)) return false;
        return !v.frozen||effect(s,MARVEL_PR_PAUSE_ART,1,0);
    }
    if (e==MARVEL_FSM_EXIT) return effect(s,MARVEL_PR_STOP_NORMAL,0,0);
    if (e!=MARVEL_FSM_TICK) return true;
    bool dir=false,consumed=false;
    if (!effect(s,MARVEL_PR_UPDATE_NORMAL,0,dt)||!sprint(s,&v,dt,&dir)) return false;
    if (v.frozen) return true;
    *s->local_timer-=dt;
    if (*s->local_timer<=0.0f) {
        if (!query(s,MARVEL_PR_SPRINT_CHECK,dir,0,&consumed)) return false;
        return consumed||effect(s,MARVEL_PR_SELECT_MOVEMENT,1,dt);
    }
    if (!query(s,MARVEL_PR_POWER_CHECK,0,0,&consumed)) return false;
    if (consumed) return true;
    if (!query(s,MARVEL_PR_SPECIAL_CHECK,0,0,&consumed)) return false;
    if (consumed) return true;
    if (!read(s,&v)) return false;
    if (!v.has_team_swap_target) return true;
    if (!query(s,MARVEL_PR_SWAP_BUTTON_BUFFERED,5,0,&consumed)) return false;
    if (!consumed) return true;
    if (!read(s,&v)||v.hero_limit<=0||v.current_hero_index<0||v.current_hero_index>=v.hero_limit)
        return false;
    const int next=(v.current_hero_index+1)%v.hero_limit;
    if (!query(s,MARVEL_PR_HERO_READY_FOR_TEAM_SWAP,next,0,&consumed)) return false;
    if (!consumed) return true;
    /* Source reads current index and limit again for the switch. */
    if (!read(s,&v)||v.hero_limit<=0||v.current_hero_index<0||v.current_hero_index>=v.hero_limit)
        return false;
    return effect(s,MARVEL_PR_SWITCH_HURT_HERO,(v.current_hero_index+1)%v.hero_limit,0)&&
           effect(s,MARVEL_PR_MARK_JUST_SWAPPED,1,0);
}
static bool fall(MarvelStockPlayerReceiverFsm *s,MarvelStockFsmEvent e,float dt,MarvelPlayerReceiverView v)
{
    if (e==MARVEL_FSM_ENTER)
        return effect(s,MARVEL_PR_CLEAR_FLYING,0,0)&&effect(s,MARVEL_PR_PLAY_ASCEND,0,0)&&
               effect(s,MARVEL_PR_START_KNOCKDOWN,0,0)&&effect(s,MARVEL_PR_CAN_BE_HURT,0,0)&&
               effect(s,MARVEL_PR_WAIT_FOR_COLLISION,1,0)&&effect(s,MARVEL_PR_FALL_OFF_BOTTOM_IF_KO,0,0)&&
               effect(s,MARVEL_PR_PLAY_KNOCKDOWN_SOUND,0,0);
    if (e==MARVEL_FSM_EXIT)
        return effect(s,MARVEL_PR_STOP_KNOCKDOWN,0,0)&&effect(s,MARVEL_PR_CAN_BE_HURT,1,0);
    if (e==MARVEL_FSM_POST_TICK) return effect(s,MARVEL_PR_POST_KNOCKDOWN,0,dt);
    if (e!=MARVEL_FSM_TICK) return true;
    bool consumed=false,dir=false;
    if (!query(s,MARVEL_PR_HERO_SWAP_CHECK,0,0,&consumed)) return false;
    if (consumed) return true;
    if (!effect(s,MARVEL_PR_UPDATE_KNOCKDOWN,0,dt)||!sprint(s,&v,dt,&dir)) return false;
    if (!v.has_started_hit_reaction) return true;
    if (v.waiting_for_collision) return effect(s,MARVEL_PR_WAIT_FOR_COLLISION,0,0);
    if (!v.on_ground) {
        if (s->body->speed.z<=0.0f&&v.clip_is_ascend) return effect(s,MARVEL_PR_PLAY_DESCEND,0,0);
        return true;
    }
    if (v.should_knockdown_bounce)
        return effect(s,MARVEL_PR_START_FIRST_BOUNCE,1,0)&&effect(s,MARVEL_PR_PLAY_BOUNCE,0,0);
    if (!v.animator) return false; /* State30 does not guard a null animator */
    if (!v.animator_finished) return true;
    return change(s,v.is_ko?PLAYER_KO:v.active_player?PLAYER_GETUP:PLAYER_SWAPOUT);
}
static bool getup(MarvelStockPlayerReceiverFsm *s,MarvelStockFsmEvent e,float dt,MarvelPlayerReceiverView v)
{
    if (e==MARVEL_FSM_ENTER) {
        if (!isfinite(v.gravity_acceleration)||!isfinite(v.gravity_cap)) return false;
        s->body->speed=(MarvelRingPoint){0};
        s->body->acceleration=(MarvelRingPoint){0,0,v.gravity_acceleration};
        s->body->max_speed=(MarvelRingPoint){0,0,v.gravity_cap};
        return effect(s,MARVEL_PR_PLAY_DOWN,0,0)&&effect(s,MARVEL_PR_SETUP_HEAVY,0,0);
    }
    if (e==MARVEL_FSM_EXIT) {
        if (!isfinite(v.getup_invulnerability_duration)) return false;
        return effect(s,MARVEL_PR_START_GETUP_INVULNERABILITY,0,v.getup_invulnerability_duration);
    }
    if (e!=MARVEL_FSM_TICK) return true;
    const uintptr_t animator=v.animator; /* source captures this before sprint updating */
    bool dir=false,consumed=false;
    if (!sprint(s,&v,dt,&dir)) return false;
    if (!animator) return true;
    if (animator!=v.animator) return false; /* no replacement during bounded source scheduler */
    if (!v.animator_finished) return true;
    if (v.clip_is_down) return effect(s,MARVEL_PR_PLAY_GETUP,0,0);
    if (!query(s,MARVEL_PR_HEAVY_CHECK,0,dt,&consumed)) return false;
    if (consumed) return true;
    if (!query(s,MARVEL_PR_SPRINT_CHECK,dir,0,&consumed)) return false;
    return consumed||effect(s,MARVEL_PR_SELECT_MOVEMENT,1,dt);
}
static bool ko(MarvelStockPlayerReceiverFsm *s,MarvelStockFsmEvent e,float dt,MarvelPlayerReceiverView v)
{
    if (e==MARVEL_FSM_ENTER) {
        if (!effect(s,MARVEL_PR_CAN_BE_HURT,0,0)||!effect(s,MARVEL_PR_CLEAR_DEATH_COMPLETED,0,0)||
            !effect(s,MARVEL_PR_PLAY_CURRENT_KO_SOUND,0,0)||!effect(s,MARVEL_PR_PLAY_SECONDARY_KO_SOUND,0,0)||
            !effect(s,MARVEL_PR_START_DEATH,0,0)||!effect(s,MARVEL_PR_PLAY_KO,0,0)||!read(s,&v))
            return false;
        s->body->max_speed.x=s->body->max_speed.y=0.0f;
        if (!isfinite(v.ko_duration_single)||!isfinite(v.ko_duration_multi)) return false;
        *s->local_timer=v.another_living_registered_player?v.ko_duration_multi:v.ko_duration_single;
        if (!effect(s,MARVEL_PR_PLAY_DEFAULT_KO_SOUND,0,0)||!read(s,&v)||
            (v.current_character_info_exists&&!effect(s,MARVEL_PR_PLAY_CURRENT_KO_SOUND,0,0))) return false;
        return effect(s,MARVEL_PR_FALL_OFF_BOTTOM_IF_KO,0,0)&&
               effect(s,MARVEL_PR_STOP_SPECIAL_HOLD,1,0)&&effect(s,MARVEL_PR_CLEAR_KO_AT_REST,0,0);
    }
    if (e==MARVEL_FSM_EXIT) {
        if (!effect(s,MARVEL_PR_CLEAR_DEATH_COMPLETED,0,0)||!read(s,&v)) return false;
        if (s->fsm->next!=3&&v.hp==0&&!effect(s,MARVEL_PR_RESTORE_HP,v.max_hp,0)) return false;
        return effect(s,MARVEL_PR_CAN_BE_HURT,1,0)&&effect(s,MARVEL_PR_CAMERA_BOTTOM,1,0)&&
               effect(s,MARVEL_PR_CLEAR_KO_AT_REST,0,0);
    }
    if (e!=MARVEL_FSM_TICK) return true;
    if (!v.animator) return false;
    if (v.animator_finished&&v.clip_is_bounce&&
        (!effect(s,MARVEL_PR_PLAY_KO,0,0)||!read(s,&v))) return false;
    if (v.hp>0) return change(s,PLAYER_IDLE);
    if (*s->local_timer>0.0f) *s->local_timer-=dt;
    if (*s->local_timer>0.0f||v.death_completed) return true;
    if (!effect(s,MARVEL_PR_MARK_DEATH_COMPLETED,0,0)||!read(s,&v)||
        v.hero_count<=0||v.current_hero_index<0||v.current_hero_index>=v.hero_count)
        return false;
    const int next=(v.current_hero_index+1)%v.hero_count; /* Heroes.Count, not HeroLimit */
    const bool living=v.reserve_exists&&v.reserve_living;
    if (!effect(s,MARVEL_PR_SET_FORCE_NET_SYNC,1,0)) return false;
    if (!living) return true;
    return effect(s,MARVEL_PR_RESERVE_TAKE_OVER,0,0)&&effect(s,MARVEL_PR_SWITCH_KO_HERO,next,0);
}

bool marvel_stock_player_receiver_invoke(void *opaque,int state,MarvelStockFsmEvent event,float dt)
{
    MarvelStockPlayerReceiverFsm *s=opaque;
    if (!s||!isfinite(dt)||dt<0.0f) return false;
    if (state!=PLAYER_HURT&&state!=PLAYER_FALL&&state!=PLAYER_GETUP&&state!=PLAYER_KO)
        return s->ops.other_native_state&&s->ops.other_native_state(s->ops.ctx,state,event,dt);
    MarvelPlayerReceiverView v={0};
    if (!read(s,&v)) return false;
    switch (state) {
    case PLAYER_HURT: return hurt(s,event,dt,v);
    case PLAYER_FALL: return fall(s,event,dt,v);
    case PLAYER_GETUP: return getup(s,event,dt,v);
    case PLAYER_KO: return ko(s,event,dt,v);
    default: return false;
    }
}

bool marvel_stock_player_receiver_change_incoming(MarvelStockPlayerReceiverFsm *s,unsigned destination,
        uintptr_t result,const MarvelOrdinaryHitResult *hit)
{
    MarvelPlayerReceiverView v={0};
    if (!hit||!result||!read(s,&v)||!v.pending_result_exists||v.pending_result!=result) return false;
    const bool normal_reaction=hit->kind==MARVEL_HIT_NORMAL&&(hit->data.reaction_bits&1u)!=0;
    if (destination==PLAYER_HURT) return normal_reaction&&change(s,(int)destination);
    if (destination==PLAYER_FALL)
        return (normal_reaction||hit->kind==MARVEL_HIT_KNOCKDOWN)&&change(s,(int)destination);
    return false;
}
