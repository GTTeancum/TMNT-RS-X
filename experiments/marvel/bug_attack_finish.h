#ifndef MARVEL_BUG_ATTACK_FINISH_H
#define MARVEL_BUG_ATTACK_FINISH_H
#include <stdbool.h>

typedef enum MarvelBugFinishState {
    MARVEL_BUG_FINISH_ROAM=5,
    MARVEL_BUG_FINISH_IDLE=7,
    MARVEL_BUG_FINISH_SEEK=8
} MarvelBugFinishState;

typedef struct MarvelBugFinishSample {
    bool authority, ordinary_local, grudge_reaction_active;
    bool spawn_attack, has_target, has_slot, slot_ring_has_token;
    bool on_ground,flying,pit_treated_as_floor;
    float movement_cooldown;
} MarvelBugFinishSample;

typedef struct MarvelBugFinishOps {
    bool (*read)(void *,MarvelBugFinishSample *);
    bool (*zero_current_step)(void *);
    bool (*clear_spawn_attack)(void *);
    bool (*set_target_null)(void *,bool);
    bool (*release_actual_ring_token)(void *,bool);
    bool (*release_current_slot)(void *);
    bool (*change_state)(void *,MarvelBugFinishState);
} MarvelBugFinishOps;

/* Terminal portion of Enemy.FinishAttack after continuation is unavailable
 * or rejected. Does not decide whether the combo continues. Source calls
 * may change target/slot synchronously, so subsequent guards read live state. */
bool marvel_bug_finish_terminal(const MarvelBugFinishOps *ops,void *ctx);
#endif
