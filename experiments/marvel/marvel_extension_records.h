#ifndef MARVEL_EXTENSION_RECORDS_H
#define MARVEL_EXTENSION_RECORDS_H

#include <stdint.h>

/* Native semantic record declarations, not a dumpable C-struct wire ABI.
 * Loader decodes each fixed-width field before making these views available. */
typedef struct MarvelExtId { uint8_t bytes[16]; } MarvelExtId;
typedef struct MarvelExtText { uint32_t offset, length; } MarvelExtText;
typedef struct MarvelExtRows { uint32_t first, count; } MarvelExtRows;

enum MarvelExtObjectiveKind {
    MARVEL_EXT_OBJECTIVE_BREAKABLE_SPAWNER=1, MARVEL_EXT_OBJECTIVE_DRONE_DETECT=2,
    MARVEL_EXT_OBJECTIVE_PATH_SELECTION_UNSUPPORTED=3, MARVEL_EXT_OBJECTIVE_AVOID_ATTACK=4,
    MARVEL_EXT_OBJECTIVE_BREAKABLE_DEATH=5, MARVEL_EXT_OBJECTIVE_MULTI_HIT=6,
    MARVEL_EXT_OBJECTIVE_DEFEAT_ENEMIES=7, MARVEL_EXT_OBJECTIVE_SPECIAL_ATTACK=8,
    MARVEL_EXT_OBJECTIVE_TOSSED_IN_PIT=9, MARVEL_EXT_OBJECTIVE_PERFORM_HIT=10
};

typedef struct MarvelExtObjectiveStage {
    MarvelExtText stage_key;  /* source StageData.Name; exact not localized */
    int32_t source_stage_index;
    MarvelExtRows objectives; /* author's order, not TMNT's difficulty filter */
} MarvelExtObjectiveStage;

typedef struct MarvelExtAttackRef {
    MarvelExtId indexed, attack_stats_id; /* effective matcher uses second ID */
} MarvelExtAttackRef;

typedef struct MarvelExtObjective {
    uint32_t kind;
    MarvelExtId id;
    int32_t count;
    MarvelExtText reward_cube, title, completed, failed, updated;
    MarvelExtText attack_label, character, specific_section, target_scene;
    MarvelExtRows attacks, targets; /* tables of MarvelExtAttackRef and MarvelExtText */
} MarvelExtObjective;

enum MarvelExtSpawnOwnerKind {
    MARVEL_EXT_SPAWN_OWNER_INLINE_SCENE_ROW=1, MARVEL_EXT_SPAWN_OWNER_POOL_TEMPLATE_ROW=2
};

typedef struct MarvelExtSpawnOwner {
    uint32_t owner_kind;
    MarvelExtText source_container; /* original registered scene/pool content key */
    uint32_t source_row; /* original ordinal within that typed container */
    MarvelExtId authored_object_id; /* cross-check after native row resolution */
    MarvelExtRows recipes; /* original order in GUID table, zero count is allowed */
    uint32_t has_legacy_ref; /* only set from explicitly decoded owner field */
    MarvelExtId legacy_ref; /* keep separate until true Enemy.Init */
    MarvelExtId spawn_attack;
    uint32_t spawn_attack_ignore_move_to_start, spawn_attack_use_enemy_direction;
    MarvelExtText spawn_custom_animation;
} MarvelExtSpawnOwner;

/* Recipe contents are a separate dependency, not materialized by this
 * projection. A resolver may find an actual zero-action record. */
typedef struct MarvelExtSpawnRecipeIndex {
    MarvelExtId id;
    MarvelExtText name;
    MarvelExtRows actions;
} MarvelExtSpawnRecipeIndex;

#endif
