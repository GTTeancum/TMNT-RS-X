#ifndef MARVEL_DAMAGE_PREP_PROJECT_H
#define MARVEL_DAMAGE_PREP_PROJECT_H

/* Content preparation only. The neutral records do not import cooked readers. */
#include "marvel_damage_prep_facts.h"
#include "cooked_game_settings.h"
#include "cooked_stage01_roles.h"

typedef enum MarvelDamagePrepResult {
    MARVEL_DAMAGE_PREP_OK,
    MARVEL_DAMAGE_PREP_BAD_ARGUMENT,
    MARVEL_DAMAGE_PREP_SOURCE_INVALID,
    MARVEL_DAMAGE_PREP_SOURCE_UNSUPPORTED,
    MARVEL_DAMAGE_PREP_FIELDS_REJECTED,
    MARVEL_DAMAGE_PREP_TYPE_UNRESOLVED
} MarvelDamagePrepResult;

/* Reads the complete decoded, typed GameSettings asset from byte zero.
 * Supply both selected_final_name and type_out for one optional exact
 * final DamageTypeID name lookup, or neither. A supplied empty/unresolved
 * name has no matching type. The source's last exact row wins.
 * No out-parameter (except issue) is changed unless this returns OK.
 * Keep input/output storage nonaliasing. */
MarvelDamagePrepResult marvel_damage_project_settings(MarvelCookedBytes,
    const MarvelCookedBytes *selected_final_name,MarvelDamagePrepScalars *,
    MarvelDamagePrepTypeFacts *type_out,MarvelCookedGameSettingsIssue *issue);

/* Invoke inside the existing original row reader, with its typed prefix
 * and cursor immediately after the common GameObject2d prefix. Accept only
 * fully handled Enemy serializer classes and consume the whole bounded
 * row. Outer scene callers must still stage until whole scene EOF. Upon
 * failure neither cursor nor facts are changed. No live actor binding. */
MarvelDamagePrepResult marvel_damage_project_enemy(const MarvelCookedObjectPrefix *,
    MarvelCookedReader *bounded_row,MarvelDamagePrepEnemyFacts *);

#endif
