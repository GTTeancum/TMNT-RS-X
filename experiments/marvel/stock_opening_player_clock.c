#include "stock_opening_player_clock.h"
#include <math.h>

static bool valid(const MarvelStockOpeningPlayerClock *s,float dt)
{
    return s&&s->base&&s->read&&s->phase&&isfinite(dt)&&dt>=0.0f;
}
#define MSP(x) s->phase(s->actor,MSP_##x,dt)
#define READ() s->read(s->actor,&v)

bool marvel_stock_opening_player_tick(MarvelStockOpeningPlayerClock *s,float dt)
{
    MarvelStockOpeningPlayerView v={0};
    if (!valid(s,dt)||!READ()||!v.known_local_nonflying||v.room_exit||v.cheat_player_bot)
        return false;
    if (!MSP(SWAP_IN_FX_AND_TRAIL)||!MSP(CHECK_AUTHORITY_CRUSH)||!READ()) return false;
    if (!v.current_hero_info) return true;
    if (s->in_combat_timer>0.0f) s->in_combat_timer-=dt;
    if (!MSP(FLIGHT_DOUBLE_TAP_TRACKER)||!READ()) return false;

    if (v.is_hp_alive) {
        if (v.in_combat||(v.recover_health_rule&&!v.cutscene_pointer)) {
            if (!MSP(REFILL_CURRENT_HERO_HP)) return false;
        }
        if (v.secondary_exists&&!v.secondary_active&&!v.recover_health_rule) {
            if (!MSP(REFILL_INACTIVE_HERO_HP)) return false;
        }
        if (v.has_control&&!MSP(TEAM_PASSIVE_ACTIONS)) return false;
        if (!MSP(REGEN_CURRENT)||!READ()) return false;
        if (v.secondary_exists&&!v.secondary_active&&!MSP(REGEN_INACTIVE)) return false;
        if (!READ()) return false;
        if (v.has_control&&v.fsm_state!=39&&!MSP(CLIMB_OUT_POSITION)) return false;
    }
    s->time_since_attack+=dt;
    s->swap_cancel_into_power-=dt;
    if (s->team_swap_target_timer>0.0f) s->team_swap_target_timer-=dt;
    else if (!MSP(CLEAR_SWAP_TARGET_WHEN_PRESENT)) return false;

    if (!READ()) return false;
    if (v.actual_camera_is_beat_em_up) {
        if (!s->base->body) return false;
        if (v.fsm_state==38||v.fsm_state==1||v.fsm_state==39||
            ((v.fsm_state==9||v.fsm_state==30)&&v.z<0.0f&&v.vz<0.0f))
            s->base->body->mask&=~(unsigned)MARVEL_BODY_CAMERA;
        else s->base->body->mask|=MARVEL_BODY_CAMERA;
    }
    if (!MSP(UPDATE_BACKBUFFERS)||!MSP(COMBAT_RING_LATE_TICK)||!MSP(RESET_BOT_DIRECTION)||
        !marvel_stock_character_tick(s->base,dt)||!READ())
        return false;

    if (v.grab_recovery) {
        s->grab_recovery_timer-=dt;
        if (s->grab_recovery_timer<0.0f&&!MSP(EXIT_GRAB_RECOVERY)) return false;
    }
    if (v.player_info&&s->combo_expiration_timer>0.0f&&!v.cutscene_pointer) {
        s->combo_expiration_timer-=dt;
        if (!MSP(SET_COMBO_TIMER)||(s->combo_expiration_timer<=0.0f&&!MSP(EXPIRE_COMBO_POINTS)))
            return false;
    }
    if (s->last_show_player_id<10.0f) s->last_show_player_id+=dt;
    if (v.has_control) {
        if (s->spawn_id_show_timer<2.0f) s->spawn_id_show_timer+=dt;
        if (!MSP(SHOW_PLAYER_ID_INPUT)) return false;
    }
    if (!READ()) return false;
    if (v.actual_grounded&&!v.is_ko&&!v.is_in_ko_state) {
        if (v.cutscene_pointer&&v.fsm_state!=1&&v.is_active_player_object) {
            if (!MSP(CHANGE_TO_CUTSCENE)) return false;
        } else if (v.should_celebrate&&!MSP(CHANGE_TO_CELEBRATE)) return false;
        if (!MSP(RESET_DOUBLE_JUMP)) return false;
    }

    return READ()&&(!v.actual_grounded||!(fabsf(v.previous_displacement_z)<16.0f)||
                    !v.visible_on_screen||!v.spawn_dropping_in||MSP(CLEAR_SPAWN_DROPPING_IN));
}

bool marvel_stock_opening_player_post(MarvelStockOpeningPlayerClock *s,float dt)
{
    MarvelStockOpeningPlayerView v={0};
    if (!valid(s,dt)||!marvel_stock_character_post(s->base,dt)||!READ()) return false;
    if (v.scene_freeze_remaining>0.0f) return true;
    return (!v.player_info||MSP(CLEAR_JUST_SWAPPED))&&MSP(CHECK_SPECIAL_ACTIVATION_FREEZE_ELSE_HOLD)&&
           MSP(CHECK_ATTACK_INTERRUPTED)&&MSP(REFRESH_ENERGY_AND_AMMO_IF_CHANGED);
}
#undef READ
#undef MSP
