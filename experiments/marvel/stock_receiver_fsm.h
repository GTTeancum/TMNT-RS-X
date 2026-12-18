#ifndef MARVEL_STOCK_RECEIVER_FSM_H
#define MARVEL_STOCK_RECEIVER_FSM_H
#include "stock_actor_fsm.h"
#include "stock_displacement.h"
#include "native_hit_reaction.h"
#include "game_rng.h"

typedef enum MarvelStockReceiverFsmKind { MARVEL_RECEIVER_FSM_BUG,MARVEL_RECEIVER_FSM_GARBAGE } MarvelStockReceiverFsmKind;
typedef enum MarvelReceiverFsmEffect {
    MARVEL_RF_PLAY_HITSTUN,MARVEL_RF_START_NORMAL,MARVEL_RF_UPDATE_NORMAL,MARVEL_RF_STOP_NORMAL,
    MARVEL_RF_FACE_NORMAL_INSTIGATOR,MARVEL_RF_ENEMY_FINISH_HURT,
    MARVEL_RF_IGNORE_REPLICATED_SPEED,MARVEL_RF_DEFER_RING_RELEASE,MARVEL_RF_CLEAR_FLYING,
    MARVEL_RF_START_KNOCKDOWN,MARVEL_RF_UPDATE_KNOCKDOWN,MARVEL_RF_POST_KNOCKDOWN,MARVEL_RF_STOP_KNOCKDOWN,
    MARVEL_RF_START_PREDEATH,MARVEL_RF_END_PREDEATH,MARVEL_RF_UPDATE_PREDEATH,
    MARVEL_RF_WAIT_FOR_COLLISION,MARVEL_RF_SUGGEST_KNOCKDOWN_REPLICATION,MARVEL_RF_FORCE_REPLICATION,
    MARVEL_RF_CLEAR_FORCE_TARGET,MARVEL_RF_SET_PREVIOUS_INSTIGATOR_FORCE_TARGET,
    MARVEL_RF_CLEAR_ACTIVE_IN_WAVE,MARVEL_RF_START_BOUNCE,MARVEL_RF_PLAY_BOUNCE,
    MARVEL_RF_MARK_LARGE_BOUNCE_FINISHED,MARVEL_RF_PLAY_DESCEND,MARVEL_RF_PLAY_DOWN,MARVEL_RF_PLAY_GETUP,
    MARVEL_RF_DISABLE_CAMERA_BOTTOM,MARVEL_RF_CLEAR_CAMERA_MASK,MARVEL_RF_SEND_76,MARVEL_RF_DIE,MARVEL_RF_START_DEATH,
    MARVEL_RF_PLAY_DEATH_FX,MARVEL_RF_DROP_PICKUP,MARVEL_RF_PLAY_KO_ART,MARVEL_RF_STOP_ART,
    MARVEL_RF_SET_VISIBLE,MARVEL_RF_STOP_BODY_ATTACK,MARVEL_RF_END_DEATH,
    MARVEL_RF_CLEAR_DEATH_EXPLOSION_ARMED,MARVEL_RF_DISABLE_OWN_DAMAGE,MARVEL_RF_REQUEST_DESPAWN,
    MARVEL_RF_SET_CAN_BE_HURT,MARVEL_RF_PLAY_PREDEATH_ART,MARVEL_RF_FACE_PROP_HIT,
    MARVEL_RF_CAPTURE_PROP_INSTIGATOR,MARVEL_RF_PROP_PICKUP_ACTION,MARVEL_RF_PROP_DEATH_ATTACK_1,
    MARVEL_RF_PROP_DEATH_ATTACK_2,MARVEL_RF_PROP_SHADOW_ACTION,
    MARVEL_RF_PROP_HURT_FLASH,MARVEL_RF_PROP_HURT_SHAKE,MARVEL_RF_STORE_CURRENT_HIT,
    MARVEL_RF_PROP_CLEAR_COLOR_TIMER,MARVEL_RF_PROP_DEATH_AUDIO,MARVEL_RF_PROP_SEND_46
} MarvelReceiverFsmEffect;

typedef struct MarvelReceiverFsmView {
    bool authority,supported,dead,is_ko,has_body,is_flying_type,flying,face_instigator_on_hit;
    bool pending_result_exists,current_result_exists,current_result_fresh_death;
    uintptr_t pending_result,current_result,current_instigator,pending_instigator;
    bool deactivate_on_death,death_explosion_armed,despawn_on_death,death_fx_active;
    bool frozen,hit_reaction_started,wait_for_collision,knockdown_paused,on_ground;
    bool predeath_timer_present,predeath_timer_expired,ongoing_burn,can_bounce,should_bounce;
    bool large_bounce_finished,live_clip_is_bounce,live_clip_is_ascending,live_clip_is_descending;
    bool ascending_differs_from_descending,clip_finished,getup_art_valid;
    bool prop_predeath_art_exists,prop_predeath_art_valid,prop_face_hit,prop_flash,prop_shake;
    bool prop_despawn_at_predeath,prop_despawn_at_death;
    bool prop_death_art_exists,prop_death_has_impulse,prop_death_has_color;
    int actual_hit_sign;
    float gravity_accel,gravity_cap,hurt_duration,world_z,current_damage_bounce_factor;
    float flying_recovery_min,flying_recovery_max,getup_delay,prop_predeath_art_seconds;
    float death_blink_interval,death_blink_duration;
} MarvelReceiverFsmView;

typedef struct MarvelReceiverFsmOps {
    void *ctx;
    bool (*read)(void *,MarvelReceiverFsmView *);
    /* Each operation maps to the actual source adapter. The two shared hit
     * effects must use the same pending/current attacks, thaw/body clocks,
     * and can synchronously interact with the actor's real native FSM. */
    bool (*effect)(void *,MarvelReceiverFsmEffect,int,float);
    /* Local Breakable.ProcessAttackResult audio receives the actual outer
     * result, not CurrentHit after Exit may have changed its attachment. */
    bool (*prop_processed_sounds)(void *,uintptr_t);
    /* UpdatePreDeath returns live native callback's boolean, distinct from
     * successfully delivering the operation; the Bug caller discards it. */
    bool (*update_predeath)(void *,float,bool *);
    /* Actual registered implementation for all other states: notably old
     * Enemy Attack/Spawning Exit and Breakable Idle Enter/Tick. */
    MarvelStockFsmInvoke other_native_state;
} MarvelReceiverFsmOps;

typedef struct MarvelStockReceiverFsm {
    MarvelStockFsm *fsm; /* existing real actor FSM, not a new state queue */
    MarvelSoloBody *body;
    MarvelStockDisplacement *motion;
    float *local_timer,*flying_recover_timer;
    MarvelGameRng *global_rng;
    MarvelStockReceiverFsmKind kind;
    MarvelReceiverFsmOps ops;
    bool started_death_blink; /* authored Enemy state field, not a clock */
} MarvelStockReceiverFsm;

bool marvel_stock_receiver_fsm_invoke(void *,int,MarvelStockFsmEvent,float);
bool marvel_stock_receiver_fsm_change_incoming(MarvelStockReceiverFsm *,unsigned,uintptr_t,
                                                 const MarvelOrdinaryHitResult *);
bool marvel_stock_receiver_fsm_garbage_result(MarvelStockReceiverFsm *,uintptr_t,const MarvelOrdinaryHitResult *);
#endif
