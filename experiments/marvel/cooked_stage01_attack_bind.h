#ifndef MARVEL_COOKED_STAGE01_ATTACK_BIND_H
#define MARVEL_COOKED_STAGE01_ATTACK_BIND_H
#include "cooked_bug_attacks.h"
#include "cooked_stage01_catalog.h"
#include "native_bug_offense.h"
/* Uses the already typed, fully consumed Scene role fields, their true
 * nested list paths and actor identity. No manually supplied byte offset. */
bool marvel_stage01_actor_bug_attacks(const MarvelStage01TypedCatalog *,MarvelCookedGuid actor,
                                      MarvelCookedBytes attack_table,MarvelCookedOpeningBugAttacks *);
/* Reads the exact local Normal profile from the same retained typed Enemy
 * rather than copying authored numeric presets into native AI. */
bool marvel_stage01_actor_bug_ai_config(const MarvelStage01TypedCatalog *,MarvelCookedGuid,
                                        const MarvelCookedOpeningBugAttacks *,
                                        MarvelBugOffenseConfig *);
#endif
