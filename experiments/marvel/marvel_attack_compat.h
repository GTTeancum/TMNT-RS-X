#ifndef MARVEL_ATTACK_COMPAT_H
#define MARVEL_ATTACK_COMPAT_H

#include <stdbool.h>
#include <stdint.h>

/* Pure product choices for the single existing native Character attack path.
 * TMNT does not call these policy selectors. No actor store or attack clock. */
typedef struct MarvelAttackStartPolicy {
    bool stop_planar_max,hard_stop_planar,apply_authored_vertical_antic;
    bool commit_before_play;
} MarvelAttackStartPolicy;
MarvelAttackStartPolicy marvel_attack_start_policy(bool keep_antic_speed,bool keep_speed_if_combo,
    bool actual_from_combo,bool hard_stop_on_start,bool vertical_antic);

/* Called once after shared Animator.Finished; names are already compared in
 * the native animator. Pending timers and animator mutation remain native. */
typedef enum MarvelAttackClipEnd {
    MARVEL_ATTACK_CLIP_WAIT,MARVEL_ATTACK_CLIP_START_LOOP,MARVEL_ATTACK_CLIP_FINISH
} MarvelAttackClipEnd;
MarvelAttackClipEnd marvel_attack_clip_end(unsigned phase,bool current_is_start,bool current_is_loop,
     bool current_is_recovery,bool authored_loop_exists,bool authored_recovery_exists);

/* For the Marvel grounded branch only, the original scans the old live
 * animator and uses the full frame-duration sum. Pass the native animator
 * result, not the newly selected attack clip or a synthetic duration. */
bool marvel_attack_ground_homing(float old_clip_full_duration,float *seconds);

typedef uint64_t MarvelAttackIdentity;
typedef struct MarvelPlayerAttackNotice {
    MarvelAttackIdentity sender,attack;
} MarvelPlayerAttackNotice; /* attack identity may be 0 if source argument null */
typedef struct MarvelAttackNoticeSink {
    void *ctx;
    /* Synchronous Scene broadcast of product symbol PlayerAttackStarted, not
     * a target-send or queue. Reuse existing reverse-registration traversal. */
    bool (*broadcast_player_started)(void *,const MarvelPlayerAttackNotice *);
} MarvelAttackNoticeSink;
bool marvel_player_attack_notice(const MarvelAttackNoticeSink *,MarvelAttackIdentity sender,
                                 MarvelAttackIdentity exact_attack_argument);

typedef struct MarvelPreventiveListenerOps {
    void *ctx;
    /* Read real target identity and an existing FSM semantic state. The
     * admitted source states are Roaming5, Idle7, and Seeking8. */
    bool (*read_target_gate)(void *,MarvelAttackIdentity recipient,MarvelAttackIdentity *current_target,
                              bool *actual_state_admits);
    bool (*read_authored_cast)(void *,MarvelAttackIdentity attack,bool *damage_type_resolves,
                               bool *can_be_blocked,bool *is_melee_with_projectile_steps);
    bool (*can_block_unblockable)(void *,MarvelAttackIdentity recipient,bool *);
    /* The one existing Scene/ParisMath RNG, tagged Enemy.OnPlayerStartedAttack. */
    bool (*draw_global)(void *,double *);
    bool (*read_previous_projectile)(void *,MarvelAttackIdentity recipient,bool *);
    bool (*read_chance)(void *,MarvelAttackIdentity recipient,bool repeated_projectile,float *);
    bool (*read_native_can_block)(void *,MarvelAttackIdentity recipient,bool *);
    /* GameObject2d.Position2D is world XY, no Z or render projection. */
    bool (*read_position2d_distance)(void *,MarvelAttackIdentity recipient,MarvelAttackIdentity sender,float *);
    bool (*read_max_distance)(void *,MarvelAttackIdentity recipient,int *);
    bool (*face)(void *,MarvelAttackIdentity recipient,MarvelAttackIdentity sender);
    bool (*change_to_block)(void *,MarvelAttackIdentity recipient);
    /* Native owner routes symbolic block notice (retail #103), self-targeted.
     * Retail handler changes state only for RemoteRole==1, avoiding re-entry
     * on an already-entered local enemy. */
    bool (*send_self_block_notice)(void *,MarvelAttackIdentity recipient,MarvelAttackIdentity sender);
    bool (*set_previous_projectile)(void *,MarvelAttackIdentity recipient,bool);
} MarvelPreventiveListenerOps;

bool marvel_attack_preventive_listener(const MarvelPreventiveListenerOps *,MarvelAttackIdentity recipient,
                                      const MarvelPlayerAttackNotice *);

#endif
