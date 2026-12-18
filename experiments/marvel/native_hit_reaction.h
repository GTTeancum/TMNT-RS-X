#ifndef MARVEL_NATIVE_HIT_REACTION_H
#define MARVEL_NATIVE_HIT_REACTION_H
#include "solo_body_contact.h"
#include "stock_hurt_health.h"

typedef struct MarvelQuickHits {
    int count;
    float remaining,window,post_recovery_ignore;
} MarvelQuickHits;
typedef enum MarvelSignedHitKind {
    MARVEL_HIT_NORMAL=0,MARVEL_HIT_NONE=1,MARVEL_HIT_KNOCKDOWN=2,
    MARVEL_HIT_ARMOR=3,MARVEL_HIT_REINFORCED_BREAK=6
} MarvelSignedHitKind;
typedef struct MarvelOrdinaryHitData {
    float effective,freeze_seconds,hurt_seconds,shove_speed,shove_decel;
    MarvelRingPoint normal;
    unsigned reaction_bits;
    bool admitted,authority,has_unhandled_damage_rules,grounded,can_die;
    bool currently_ko_state,currently_armored,can_knockdown,can_ko_damage,damage_type_does_knockdown,damage_info_knockdown;
    int knockdown_threshold;
} MarvelOrdinaryHitData;
typedef struct MarvelOrdinaryHitResult {
    MarvelSignedHitKind kind;
    int hp_before,hp_after,damage_done;
    bool damage_accepted,was_on_ground,victim_just_died,used_player_fallback_kd;
    MarvelOrdinaryHitData data;
} MarvelOrdinaryHitResult;
typedef enum MarvelHitActorKind { MARVEL_HIT_BUG,MARVEL_HIT_PLAYER } MarvelHitActorKind;
typedef enum MarvelHitRoute {
    MARVEL_HIT_STAY,MARVEL_BUG_ROUTE_HURT=11,MARVEL_BUG_ROUTE_KNOCKDOWN=13,
    MARVEL_BUG_ROUTE_KO=15,MARVEL_PLAYER_ROUTE_HURT=28,MARVEL_PLAYER_ROUTE_KNOCKDOWN=30
} MarvelHitRoute;
typedef enum MarvelHurtEvent {
    MARVEL_HURT_PLAY_HITSTUN,MARVEL_HURT_FREEZE_VICTIM,MARVEL_HURT_FREEZE_INSTIGATOR,
    MARVEL_HURT_CAMERA_SHAKE,MARVEL_HURT_FACE_INSTIGATOR,MARVEL_HURT_CLEAR_PLAYER_BUFFER,
    MARVEL_HURT_SET_SWAP_TARGET,MARVEL_HURT_PAUSE_PLAYER_ART,MARVEL_HURT_START_SHAKE,
    MARVEL_HURT_PLAYER_SPRINT_START,MARVEL_HURT_PLAYER_SPRINT_UPDATE,
    MARVEL_HURT_PLAYER_CHECK_SPRINT,MARVEL_HURT_PLAYER_RESUME_MOVEMENT,
    MARVEL_HURT_PLAYER_CHECK_POWER,MARVEL_HURT_PLAYER_CHECK_SPECIAL,
    MARVEL_HURT_PLAYER_CHECK_SWAP,MARVEL_HURT_ENEMY_GRUDGE,
    MARVEL_HURT_ENEMY_CHANGE_STATE
} MarvelHurtEvent;
typedef struct MarvelHurtEventApi {
    void *ctx;
    /* Synchronous source calls. The boolean result is read only for the
     * named Player CHECK_* helpers that can consume this visit's input,
     * and FREEZE_VICTIM: return the actual IsFrozen after that callback. */
    bool (*call)(void *ctx,MarvelHurtEvent event,int arg,float seconds);
} MarvelHurtEventApi;

typedef struct MarvelHitPushback {
    MarvelRingPoint dir,initial_speed,last_position;
    float speed,deceleration,speed_factor,decel_remaining;
    bool can_push,can_be_mirrored,mirrored,check_mirror,wait_mirror;
    struct MarvelHitPushback *instigator;
    MarvelSoloBody *instigator_body;
} MarvelHitPushback;

typedef struct MarvelOrdinaryHurt {
    MarvelHitActorKind actor;
    MarvelOrdinaryHitResult current;
    MarvelHitPushback push;
    bool present,reaction_started,saved_camera_valid,saved_camera;
} MarvelOrdinaryHurt;
typedef struct MarvelHurtFrame {
    bool frozen,visible_on_screen,can_camera_collide,can_freeze_victim,can_freeze_instigator;
    bool instigator_exists,instigator_enemy_instigator,can_shake_on_hurt,apply_pushback_on_ko;
    bool face_instigator,player_direction_present,player_swap_target_exists;
    bool local_authority,enemy_grudge_on_end,enemy_grudge_available,has_target,has_ring_slot,has_seek_destination;
    float gravity_accel,gravity_cap,hurt_factor,seek_dist_sq;
    int previous_fsm_state,enemy_hurt_return_state;
} MarvelHurtFrame;

/* Compose with the one stock numeric pass: ledger already committed. Register
 * a positive original float before the actual stock Hurt dispatch. Then pass
 * the resulting health outcome into classification; no second HP mutation.
 * Source eligibility excludes alternate grab/guard/forced-damage pipelines. */
bool marvel_hurt_clock_tick(MarvelQuickHits *,float actor_dt);
bool marvel_hurt_register_positive(MarvelQuickHits *,float original_effective_damage);
bool marvel_hurt_classify(const MarvelQuickHits *,MarvelOrdinaryHitData,int actual_hp_after,
                          const MarvelStockHurtHealthOutcome *,MarvelOrdinaryHitResult *);
MarvelHitRoute marvel_hurt_route(MarvelHitActorKind,const MarvelOrdinaryHitResult *,
                                bool was_live_grounded,bool victim_in_knockdown,
                                float post_recovery_ignore,bool bug_can_knockdown_on_ko);
/* Main FSM owns StopAttack and exact old-state Exit before ENTER below,
 * including Hurt -> Hurt real exit/re-entry. Current timer is actor-owned. */
bool marvel_hurt_enter(MarvelOrdinaryHurt *,MarvelSoloBody *,float *local_timer,
                       const MarvelOrdinaryHitResult *,MarvelHurtFrame,MarvelHurtEventApi);
bool marvel_hurt_tick(MarvelOrdinaryHurt *,MarvelSoloBody *,float *local_timer,float actor_dt,
                      MarvelHurtFrame,MarvelOrdinaryHurt *instigator,MarvelSoloBody *instigator_body,
                      MarvelHurtEventApi);
void marvel_hurt_exit(MarvelOrdinaryHurt *,MarvelSoloBody *);
/* Called late within Character.Tick (after FSM and Freezable, before new body
 * pass); this reads PREVIOUS published contact. Call even outside Hurt. */
bool marvel_hurt_pushback_tick(MarvelHitPushback *,MarvelSoloBody *,float actor_dt);

#endif
