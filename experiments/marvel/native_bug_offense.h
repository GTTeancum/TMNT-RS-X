#ifndef MARVEL_NATIVE_BUG_OFFENSE_H
#define MARVEL_NATIVE_BUG_OFFENSE_H
#include "bug_attack_choice.h"
#include "solo_combat_ring.h"
#include "stock_opening_enemy_clock.h"

typedef enum MarvelBugOffenseResult {
    MARVEL_BUG_OFFENSE_UNSUPPORTED, MARVEL_BUG_OFFENSE_STAY,
    MARVEL_BUG_OFFENSE_CHANGED, MARVEL_BUG_OFFENSE_STARTED
} MarvelBugOffenseResult;

typedef struct MarvelBugOffense {
    MarvelBugChooser *chooser;
    MarvelStockOpeningEnemyClock *clock; /* canonical timer owner */
    MarvelSoloCombatRing *ring;
    MarvelGameRng *rng;
    unsigned foe;
    float distance_timer, roam_idle_timer, roam_busy_timer;
} MarvelBugOffense;

typedef struct MarvelBugOffenseConfig {
    bool zero_authored_reaction_weights;
    int32_t attack_weight,grab_weight;
    float distance_lo,distance_hi,roam_idle_lo,roam_idle_hi;
    float roam_busy_lo,roam_busy_hi,roam_during_attack_lo,roam_during_attack_hi;
    float quick_ranged_interval_normal;
} MarvelBugOffenseConfig;

typedef struct MarvelBugOffenseLive {
    bool grounded_opening_subtype, authority, has_target, can_face_target;
    bool ai_cheat_31, on_ground, player_can_be_attacked, is_fully_on_screen;
    bool visible_on_screen, fsm_has_changed;
    bool reached_close_position, strictly_waiting_to_seek_again;
    bool seek_valid, has_started_next_attack_delay;
    bool ready_to_find_target, should_try_at_destination;
    int player_hp;
    float player_hp_ratio;
    unsigned state;
    float self_world_x,target_world_x;
    float self_x,self_y,target_x,target_y,seek_x,seek_y;
} MarvelBugOffenseLive;

typedef struct MarvelBugOffenseOps {
    bool (*read)(void *,MarvelBugOffenseLive *);
    bool (*ordinary_choose)(void *); /* actual chooser and ring-layer calls */
    bool (*poll_actual_ring_slot)(void *,float);
    bool (*face_live_target)(void *);
    bool (*set_seek_from_live_slot)(void *,int slot); /* actual projection and SetSeekDestination */
    bool (*change_state)(void *,unsigned);
    bool (*clear_current_enemy_attack)(void *);
    bool (*target_validation)(void *,MarvelBugChoice,int *result); /* actual IsGoodForTarget enum */
    bool (*start_entry)(void *,MarvelBugChoice,bool *started); /* actual StartEnemyAttack */
    bool (*late_idle_block)(void *,float,bool *entered); /* live guard and #103 */
    bool (*tick_idle_movement)(void *,float);
} MarvelBugOffenseOps;

/* Caller first runs Character.UpdateIdle, optional delayed FinishAttack,
 * and Enemy.UpdateTarget. The no-ranged quick-check timer side effect is kept. */
MarvelBugOffenseResult marvel_bug_idle_offense(MarvelBugOffense *,const MarvelBugOffenseConfig *,
                                              const MarvelBugOffenseOps *,void *,float);
/* Also called by StateSeeking after its optional offscreen ring repoll. */
bool marvel_bug_quick_ranged_clock(MarvelBugOffense *,const MarvelBugOffenseConfig *,
                                   const MarvelBugOffenseOps *,void *);
/* Actual Idle Enter RNG prefix before StartIdleMovement and StartIdle. */
bool marvel_bug_idle_enter_offense(MarvelBugOffense *,const MarvelBugOffenseConfig *,
                                  const MarvelBugOffenseOps *,void *,unsigned previous_state,
                                  bool *prefer_grab_slot);
/* Called only from actual movement's destination/ground acceptance. The close
 * attack staging flag intentionally suppresses this attempt. */
MarvelBugOffenseResult marvel_bug_seek_at_destination(MarvelBugOffense *,const MarvelBugOffenseConfig *,
                                                     const MarvelBugOffenseOps *,void *,bool close_attack);
/* StateSeeking's response to actual UpdateSeeking result: 0 continue, 1
 * failed, 2 arrived, 3 already changed. No supplied path or fake success. */
MarvelBugOffenseResult marvel_bug_seek_result(MarvelBugOffense *,const MarvelBugOffenseConfig *,
                                            const MarvelBugOffenseOps *,void *,unsigned,
                                            bool (*apply_initial_cooldown)(void *));
bool marvel_bug_roam_enter_offense(MarvelBugOffense *,const MarvelBugOffenseConfig *);
bool marvel_bug_roam_tick_clock(MarvelBugOffense *,float);
/* After slot action1, ready-to-find-target. Not wanting to seek calls real
 * movement/buzz; does not freeze the actor or invent a destination. */
bool marvel_bug_roam_try_seek(MarvelBugOffense *,const MarvelBugOffenseConfig *,
                             const MarvelBugOffenseOps *,void *,bool *wants_seek);
/* Call after latching the actual roaming/replication flags. Result 0 still
 * needs live movement/animation; result 3 with no choice enters Idle. */
MarvelBugOffenseResult marvel_bug_roam_result(MarvelBugOffense *,const MarvelBugOffenseConfig *,
                                            const MarvelBugOffenseOps *,void *,unsigned);
#endif
