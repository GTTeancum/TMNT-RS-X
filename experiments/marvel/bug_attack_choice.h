#ifndef MARVEL_BUG_ATTACK_CHOICE_H
#define MARVEL_BUG_ATTACK_CHOICE_H
#include "game_rng.h"

typedef enum MarvelBugChoice {
    MARVEL_BUG_NO_ATTACK=0, MARVEL_BUG_ATTACK1, MARVEL_BUG_ATTACK_COMBO, MARVEL_BUG_ATTACK_JUMP
} MarvelBugChoice;

typedef enum MarvelBugChoiceResult {
    MARVEL_BUG_CHOICE_WAIT, MARVEL_BUG_CHOICE_NONE, MARVEL_BUG_CHOICE_FOUND,
    MARVEL_BUG_CHOICE_UNSUPPORTED
} MarvelBugChoiceResult;

typedef struct MarvelBugChooser {
    float next_check;
    MarvelBugChoice selected;
} MarvelBugChooser;

typedef struct MarvelBugChoiceInput {
    /* Supplied from actual scene/actor state. The supported six opening
     * instances have exactly the three recovered ordinary melee entries. */
    bool matches_opening_melee_profile;
    bool has_target;
    float self_hp_ratio;
    float self_z,target_z,flight_floor_offset;
    float entry_cooldown[3];
} MarvelBugChoiceInput;

/* Bounded normal-selection call only: reaction=0, optional depth check
 * false, actual target separately acquired. Per-entry cooldown advancement,
 * combat ring selection, attack permission and attack execution are distinct
 * source calls, not simulated here. */
MarvelBugChoiceResult marvel_bug_try_choose(MarvelGameRng *rng,MarvelBugChooser *state,
                                           MarvelBugChoiceInput in);
#endif
