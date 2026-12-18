#ifndef MARVEL_STOCK_OPENING_PLAYER_CLOCK_H
#define MARVEL_STOCK_OPENING_PLAYER_CLOCK_H
#include "stock_character_clock.h"

typedef struct MarvelStockOpeningPlayerView {
    bool known_local_nonflying,room_exit,has_authority,cheat_player_bot;
    bool current_hero_info,active_and_living,has_control;
    bool is_hp_alive,in_combat,recover_health_rule,cutscene_pointer;
    bool secondary_exists,secondary_active;
    bool actual_camera_is_beat_em_up,actual_grounded,is_ko,is_in_ko_state,is_active_player_object;
    bool should_celebrate,grab_recovery,player_info,visible_on_screen,spawn_dropping_in;
    int fsm_state;
    float z,vz,previous_displacement_z,scene_freeze_remaining;
} MarvelStockOpeningPlayerView;

typedef enum MarvelStockOpeningPlayerPhase {
    MSP_SWAP_IN_FX_AND_TRAIL, MSP_CHECK_AUTHORITY_CRUSH,
    MSP_FLIGHT_DOUBLE_TAP_TRACKER, MSP_REFILL_CURRENT_HERO_HP,
    MSP_REFILL_INACTIVE_HERO_HP, MSP_TEAM_PASSIVE_ACTIONS,
    MSP_REGEN_CURRENT, MSP_REGEN_INACTIVE, MSP_CLIMB_OUT_POSITION,
    MSP_CLEAR_SWAP_TARGET_WHEN_PRESENT, MSP_UPDATE_BACKBUFFERS,
    MSP_COMBAT_RING_LATE_TICK, MSP_RESET_BOT_DIRECTION,
    MSP_EXIT_GRAB_RECOVERY, MSP_SET_COMBO_TIMER, MSP_EXPIRE_COMBO_POINTS,
    MSP_SHOW_PLAYER_ID_INPUT, MSP_CHANGE_TO_CUTSCENE, MSP_CHANGE_TO_CELEBRATE,
    MSP_RESET_DOUBLE_JUMP, MSP_CLEAR_SPAWN_DROPPING_IN,
    MSP_CLEAR_JUST_SWAPPED, MSP_CHECK_SPECIAL_ACTIVATION_FREEZE_ELSE_HOLD,
    MSP_CHECK_ATTACK_INTERRUPTED, MSP_REFRESH_ENERGY_AND_AMMO_IF_CHANGED
} MarvelStockOpeningPlayerPhase;

typedef struct MarvelStockOpeningPlayerClock {
    const MarvelStockCharacterClock *base;
    void *actor;
    bool (*read)(void *,MarvelStockOpeningPlayerView *);
    bool (*phase)(void *,MarvelStockOpeningPlayerPhase,float);
    float in_combat_timer,time_since_attack,swap_cancel_into_power,team_swap_target_timer;
    float grab_recovery_timer,combo_expiration_timer;
    float last_show_player_id,spawn_id_show_timer;
} MarvelStockOpeningPlayerClock;

bool marvel_stock_opening_player_tick(MarvelStockOpeningPlayerClock *,float dt);
bool marvel_stock_opening_player_post(MarvelStockOpeningPlayerClock *,float dt);
#endif
