#ifndef MARVEL_ENEMY_ATTACK_OCCURRENCE_PREP_H
#define MARVEL_ENEMY_ATTACK_OCCURRENCE_PREP_H

#include "cooked_stage01_roles.h"

typedef enum MarvelEnemyAttackListFamily {
    MARVEL_ENEMY_ATTACK_LIST_MELEE, MARVEL_ENEMY_ATTACK_LIST_RANGED
} MarvelEnemyAttackListFamily;

/* Source occurrence, not a native LvlEnemy field or emitted row. Reader
 * and state spelling borrow the actual retained cooked buffer. Distinct
 * settings and step identities must travel as a single occurrence. */
typedef struct MarvelEnemyAttackOccurrence {
    size_t object_ordinal,list_count,settings_ordinal,step_count;
    uint8_t step_ordinal;
    MarvelEnemyAttackListFamily family;
    MarvelCookedGuid actor_row_id,settings_id,final_attack_id;
    MarvelCookedBytes actor_reader,state_name;
} MarvelEnemyAttackOccurrence;

/* Decode an occurrence of the ordinary Enemy's ordered list through the
 * existing full bounded role reader. Use only on a real cooked scene visitor
 * row (same prefix, ordinal and tail). Caller stages results until scene EOF.
 * Empty lists, out-of-range/unknown roles, unsupported wire items and
 * missing/empty final AttackID fail closed. No lookup/class proof, native
 * row relation or new output format. Cursor/output unchanged on failure. */
bool marvel_enemy_attack_project_occurrence(const MarvelCookedObjectPrefix *,
    size_t object_ordinal,MarvelCookedReader *,MarvelEnemyAttackListFamily,
    size_t settings_ordinal,uint8_t step_ordinal,MarvelEnemyAttackOccurrence *);

#endif
