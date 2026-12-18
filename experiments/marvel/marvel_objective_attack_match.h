#ifndef MARVEL_OBJECTIVE_ATTACK_MATCH_H
#define MARVEL_OBJECTIVE_ATTACK_MATCH_H

#include "cooked_stage_list.h"

typedef enum MarvelObjectiveAttackMatch {
    MARVEL_OBJECTIVE_ATTACK_UNSUPPORTED,
    MARVEL_OBJECTIVE_ATTACK_MALFORMED,
    MARVEL_OBJECTIVE_ATTACK_NO_MATCH,
    MARVEL_OBJECTIVE_ATTACK_MATCH
} MarvelObjectiveAttackMatch;

/* Pure authored attack-filter policy. attack_stats_id is the actual
 * event's AttackStats.ID, or NULL when no AttackStats exists. It is neither
 * the per-damage AttackID nor a special-cast ID or the UI's attack name.
 * Caller retains story/terminal/event, target, provenance and dedup gates. */
MarvelObjectiveAttackMatch marvel_objective_match_attack(const MarvelCookedStageChallenge *,
                                                          const MarvelCookedGuid *attack_stats_id);

#endif
