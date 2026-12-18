#ifndef MARVEL_NATIVE_PLAYER_KNOCKDOWN_H
#define MARVEL_NATIVE_PLAYER_KNOCKDOWN_H
#include "native_hit_reaction.h"
#include "stock_hit_freeze.h"

typedef enum MarvelPlayerKnockdownState {
    MARVEL_PLAYER_KD_NONE=0,MARVEL_PLAYER_KD_FALL=30,MARVEL_PLAYER_KD_GETUP=33,
    MARVEL_PLAYER_KD_DEAD=38,MARVEL_PLAYER_KD_SWAPOUT=40
} MarvelPlayerKnockdownState;
typedef enum MarvelPlayerKDClip {
    MARVEL_PLAYER_KD_OTHER,MARVEL_PLAYER_KD_ASCENDING,MARVEL_PLAYER_KD_DESCENDING,
    MARVEL_PLAYER_KD_BOUNCE,MARVEL_PLAYER_KD_DOWN,MARVEL_PLAYER_KD_GETUP_CLIP,MARVEL_PLAYER_KD_KO
} MarvelPlayerKDClip;
typedef struct MarvelPlayerKDImpulse {float speed,deceleration;} MarvelPlayerKDImpulse;

typedef struct MarvelPlayerKDConfig {
    MarvelPlayerKDImpulse ground_x,ground_z;
    float gravity_accel,gravity_cap,impulse_scale,post_recovery_ignore_duration;
    float getup_invulnerability,ko_single,ko_multi;
} MarvelPlayerKDConfig;

typedef struct MarvelPlayerKDHit {
    MarvelOrdinaryHitResult resolved;
    MarvelHitRoute committed_route;
    MarvelPlayerKDImpulse launch_x,launch_z,bounce_x_override,bounce_z_override;
    float bounce_factor,camera_shake_duration;
    bool has_bounce_x_override,has_bounce_z_override;
    bool has_direction,requires_unimplemented_vertical_reposition;
} MarvelPlayerKDHit;

typedef enum MarvelPlayerKDEvent {
    MARVEL_PK_ANIM,MARVEL_PK_SET_CAN_HURT,MARVEL_PK_CLEAR_FLYING,MARVEL_PK_FACE_FROM_DAMAGE,
    MARVEL_PK_HIT_CAMERA_SHAKE,MARVEL_PK_SOUND_KD,MARVEL_PK_SOUND_BOUNCE,
    MARVEL_PK_TRY_HERO_SWAP,MARVEL_PK_SPRINT_START,MARVEL_PK_SPRINT_UPDATE,
    MARVEL_PK_KD_MIRROR_QUERY,MARVEL_PK_SETUP_CHECK_HEAVY,MARVEL_PK_TRY_HEAVY,
    MARVEL_PK_TRY_SPRINT,MARVEL_PK_RESUME_MOVEMENT,MARVEL_PK_START_GETUP_INVULN,
    MARVEL_PK_SOUND_KO_ACTOR,MARVEL_PK_SOUND_KO_INACTIVE,MARVEL_PK_START_DEATH,
    MARVEL_PK_SOUND_KO_DEFAULT,MARVEL_PK_STOP_SPECIAL_HOLD,MARVEL_PK_CLEAR_KO_AT_REST,
    MARVEL_PK_FORCE_NET_SYNC_FLAG,MARVEL_PK_LIVE_RESERVE_TAKEOVER,MARVEL_PK_SWITCH_HERO_KO,
    MARVEL_PK_RESTORE_HP,MARVEL_PK_STATE_RECEIPT,MARVEL_PK_CHANGE_IDLE,
    MARVEL_PK_SWAPOUT_ENTER,MARVEL_PK_SWAPOUT_TICK,
    MARVEL_PK_SWAPOUT_FINISH,MARVEL_PK_SWAPOUT_UNPAUSE
} MarvelPlayerKDEvent;
typedef struct MarvelPlayerKDOps {
    void *ctx;
    /* Actual existing gameplay routines, no guessed outcomes. Return is only
     * read for TRY_* and SWAPOUT_TICK (whether the actual FX animator finished).
     * When an external action changes the actual FSM, the driver must call
     * marvel_player_kd_external_exit BEFORE destination Enter. STATE_RECEIPT
     * mirrors a transition already made by this component; do not re-enter. */
    bool (*event)(void *ctx,MarvelPlayerKDEvent code,int argument,float seconds);
    MarvelStockFreezeActor *victim_freeze; /* owned stock clock, NOT advanced here */
    MarvelQuickHits *quick;
} MarvelPlayerKDOps;
typedef struct MarvelPlayerKDFrame {
    MarvelPlayerKDClip clip;
    int hp,max_hp,horizontal_value,next_hero_index;
    bool animator_available,clip_finished,is_active_hero_object,authority;
    bool visible_on_screen,can_camera_collide,reaction_paused,direction_present;
    bool instigator_can_mirror,registered_other_living_player,secondary_exists,secondary_living;
    bool current_character_info_exists;
} MarvelPlayerKDFrame;
typedef struct MarvelPlayerKD {
    MarvelPlayerKDConfig cfg;
    MarvelPlayerKDOps ops;
    MarvelPlayerKDHit hit;
    MarvelPlayerKnockdownState phase;
    bool started,waiting_collision,bounced,camera_saved,camera_valid;
    bool mirror_pending,mirror_wait,death_complete;
    float ko_timer;
} MarvelPlayerKD;

bool marvel_player_kd_init(MarvelPlayerKD *,MarvelPlayerKDConfig,MarvelPlayerKDOps);
/* Call after the real main FSM old state Exit. Entry to state30 requires the
 * actual result/incoming DamageInfo launch and bounce fields (possibly zero). */
bool marvel_player_kd_enter(MarvelPlayerKD *,MarvelSoloBody *,const MarvelPlayerKDHit *,
                            MarvelStockFreezeActor *instigator);
bool marvel_player_kd_tick(MarvelPlayerKD *,MarvelSoloBody *,float actor_dt,MarvelPlayerKDFrame);
bool marvel_player_kd_post_tick(MarvelPlayerKD *,MarvelSoloBody *);
bool marvel_player_kd_external_exit(MarvelPlayerKD *,MarvelSoloBody *,int next_fsm_state,
                                    MarvelPlayerKDFrame);
#endif
