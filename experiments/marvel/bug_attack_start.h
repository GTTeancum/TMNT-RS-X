#ifndef MARVEL_BUG_ATTACK_START_H
#define MARVEL_BUG_ATTACK_START_H
#include "bug_attack_choice.h"
#include <stdint.h>

typedef struct MarvelBugAttackInstance {
    float cooldown,priority_timer;
} MarvelBugAttackInstance;

typedef struct MarvelBugAttackStart {
    MarvelBugChoice selected_entry;
    float authored_cooldown;
    unsigned original_state;
    bool requires_move_to_start;
} MarvelBugAttackStart;

typedef struct MarvelBugAttackStartOps {
    bool (*set_current_step)(void *,unsigned);
    bool (*set_current_entry)(void *,MarvelBugChoice);
    bool (*resolve_and_set_current_attack)(void *,MarvelBugChoice,unsigned);
    bool (*change_state)(void *,unsigned);
} MarvelBugAttackStartOps;

void marvel_bug_attack_instance_reset(MarvelBugAttackInstance *instance);
bool marvel_bug_attack_instance_tick(MarvelBugAttackInstance *instance,float dt);

/* Ordinary opening melee entries, already authorized to start by the
 * original selection/spawn path. Doesn't grant or infer a combat slot or
 * token. State change invokes the real same-state exit/enter if appropriate. */
bool marvel_bug_attack_start(const MarvelBugAttackStartOps *ops,void *ctx,
                             MarvelBugAttackInstance melee[3],
                             MarvelBugChooser *chooser,MarvelBugAttackStart a);
#endif
