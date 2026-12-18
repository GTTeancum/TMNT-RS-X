#ifndef MARVEL_STOCK_PLAYER_RECEIVER_FSM_H
#define MARVEL_STOCK_PLAYER_RECEIVER_FSM_H

#include "stock_actor_fsm.h"
#include "native_hit_reaction.h"
#include <stdint.h>

typedef enum MarvelPlayerReceiverEffect {
    MARVEL_PR_START_NORMAL,MARVEL_PR_UPDATE_NORMAL,MARVEL_PR_STOP_NORMAL,
    MARVEL_PR_CLEAR_HURT_BUFFER,MARVEL_PR_FACE_HIT_INSTIGATOR,MARVEL_PR_TARGET_BUG_FOR_SWAP,
    MARVEL_PR_PLAY_HITSTUN,MARVEL_PR_PAUSE_ART,
    MARVEL_PR_SPRINT_START,MARVEL_PR_SPRINT_UPDATE,MARVEL_PR_SELECT_MOVEMENT,
    MARVEL_PR_SWITCH_HURT_HERO,MARVEL_PR_MARK_JUST_SWAPPED,
    MARVEL_PR_CLEAR_FLYING,MARVEL_PR_PLAY_ASCEND,MARVEL_PR_PLAY_DESCEND,
    MARVEL_PR_START_KNOCKDOWN,MARVEL_PR_UPDATE_KNOCKDOWN,MARVEL_PR_POST_KNOCKDOWN,MARVEL_PR_STOP_KNOCKDOWN,
    MARVEL_PR_CAN_BE_HURT,MARVEL_PR_WAIT_FOR_COLLISION,MARVEL_PR_FALL_OFF_BOTTOM_IF_KO,
    MARVEL_PR_PLAY_KNOCKDOWN_SOUND,MARVEL_PR_START_FIRST_BOUNCE,MARVEL_PR_PLAY_BOUNCE,
    MARVEL_PR_PLAY_DOWN,MARVEL_PR_SETUP_HEAVY,MARVEL_PR_PLAY_GETUP,MARVEL_PR_START_GETUP_INVULNERABILITY,
    MARVEL_PR_CLEAR_DEATH_COMPLETED,MARVEL_PR_MARK_DEATH_COMPLETED,
    MARVEL_PR_PLAY_CURRENT_KO_SOUND,MARVEL_PR_PLAY_SECONDARY_KO_SOUND,
    MARVEL_PR_START_DEATH,MARVEL_PR_PLAY_KO,MARVEL_PR_PLAY_DEFAULT_KO_SOUND,
    MARVEL_PR_STOP_SPECIAL_HOLD,MARVEL_PR_CLEAR_KO_AT_REST,MARVEL_PR_SET_FORCE_NET_SYNC,
    MARVEL_PR_RESERVE_TAKE_OVER,MARVEL_PR_SWITCH_KO_HERO,MARVEL_PR_RESTORE_HP,
    MARVEL_PR_CAMERA_BOTTOM
} MarvelPlayerReceiverEffect;
typedef enum MarvelPlayerReceiverQuery {
    MARVEL_PR_HERO_SWAP_CHECK,MARVEL_PR_POWER_CHECK,MARVEL_PR_SPECIAL_CHECK,
    MARVEL_PR_SPRINT_CHECK,MARVEL_PR_HEAVY_CHECK,MARVEL_PR_SWAP_BUTTON_BUFFERED,
    MARVEL_PR_HERO_READY_FOR_TEAM_SWAP
} MarvelPlayerReceiverQuery;

typedef struct MarvelPlayerReceiverView {
    bool supported,has_authority,has_body,flying,frozen,on_ground,is_ko,active_player;
    bool current_character_info_exists,reserve_exists,reserve_living;
    bool another_living_registered_player,death_completed;
    bool current_result_exists,instigator_exists,instigator_is_bug,instigator_is_projectile;
    bool pending_result_exists,has_team_swap_target,has_input_direction;
    bool has_started_hit_reaction,waiting_for_collision,should_knockdown_bounce;
    bool animator_finished,clip_is_ascend,clip_is_bounce,clip_is_down;
    uintptr_t animator,pending_result;
    int hp,max_hp,current_hero_index,hero_count,hero_limit;
    float walk_acceleration,gravity_acceleration,gravity_cap,hurt_duration;
    float ko_duration_single,ko_duration_multi,getup_invulnerability_duration;
} MarvelPlayerReceiverView;

typedef struct MarvelPlayerReceiverOps {
    void *ctx;
    bool (*read)(void *,MarvelPlayerReceiverView *);
    /* START/UPDATE/POST/STOP hit effects use the exact shared Character
     * operations, including actual committed result, shared freeze, movement
     * on thaw, audio and direction. No second clock or per-actor RNG here. */
    /* SELECT_MOVEMENT's integer=true; SWITCH_HURT_HERO uses the index,
     * assisted=true and reason=0; SWITCH_KO_HERO uses index, assisted=false
     * and reason=7. RESERVE_TAKE_OVER passes the old hero's live climb-out
     * position. KO/Knockdown sounds use each actual authored sound and -1
     * channel; do not deduplicate the two source calls to current KO audio. */
    bool (*effect)(void *,MarvelPlayerReceiverEffect,int,float);
    /* POWER/SPECIAL false, SWAP_BUFFER id5/consume=true, CheckHeavy uses
     * actor dt plus false,false. These return the native helpers' answer. */
    bool (*query)(void *,MarvelPlayerReceiverQuery,int,float,bool *answer);
    MarvelStockFsmInvoke other_native_state;
} MarvelPlayerReceiverOps;
typedef struct MarvelStockPlayerReceiverFsm {
    MarvelStockFsm *fsm; /* existing shared player object state machine */
    MarvelSoloBody *body;
    float *local_timer;
    MarvelPlayerReceiverOps ops;
} MarvelStockPlayerReceiverFsm;

bool marvel_stock_player_receiver_invoke(void *,int,MarvelStockFsmEvent,float);
bool marvel_stock_player_receiver_change_incoming(MarvelStockPlayerReceiverFsm *,unsigned,uintptr_t,
                                                   const MarvelOrdinaryHitResult *);

#endif
