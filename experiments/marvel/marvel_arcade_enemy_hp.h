#ifndef MARVEL_ARCADE_ENEMY_HP_H
#define MARVEL_ARCADE_ENEMY_HP_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    MARVEL_ARCADE_HP_NO_ACTION = 0,
    MARVEL_ARCADE_HP_APPLIED,
    MARVEL_ARCADE_HP_UNAVAILABLE,
    MARVEL_ARCADE_HP_INCOMPLETE
} MarvelArcadeEnemyHPResult;

/* Both values from actual game owner. A positive value outside Arcade
 * cannot activate the modifier. Easy/Normal/Hard values are 0/1/2. */
typedef struct {
    bool arcade_mode;
    int32_t active_double_hp, effective_difficulty;
} MarvelArcadeEnemyHPMode;

typedef struct {
    void *owner;
    bool (*get_max_hp)(void *, int32_t *);
    bool (*set_max_hp)(void *, int32_t);
    bool (*set_hp)(void *, int32_t);
    bool (*can_apply_ordinary_scale)(void *, bool *);
    bool (*registered_player_count)(void *, int32_t *);
    bool (*get_armor_max)(void *, int32_t *);
    bool (*set_armor_max)(void *, int32_t);
    bool (*set_armor_hp)(void *, int32_t);
    bool (*get_armor_repair_threshold)(void *, int32_t *);
    bool (*set_armor_repair_threshold)(void *, int32_t);
} MarvelArcadeEnemyHPOps;

typedef struct {
    bool captured;
    int32_t original_max_hp;
} MarvelEnemyOriginalHP;

typedef enum {
    MARVEL_ENEMY_INITIAL_COMPUTE_AFTER_BASE_INIT = 0,
    MARVEL_ENEMY_RECOMPUTE_BEFORE_BASE_RESET
} MarvelEnemyHPComputePhase;

/* Snapshot belongs to the actual Enemy allocation, not to a shared mesh,
 * template or encounter. Calls before actual base Reset use the retained
 * original value. Real max setter clamp must not be replaced by a field write. */
MarvelArcadeEnemyHPResult marvel_arcade_compute_enemy_hp(
    const MarvelArcadeEnemyHPOps *, MarvelEnemyOriginalHP *,
    MarvelEnemyHPComputePhase, MarvelArcadeEnemyHPMode, int32_t authored_multiplier);

typedef struct {
    int32_t hp, reinforced_hp, armor_repair_damage;
} MarvelBossExtraPlayerHP;

/* Existing authoritative Boss.EnterCombat continuation, once for the
 * actual reached combat entry; consumes shared base reset and its live
 * max/armor. Caller retains the real later HP sync and HUD owner. */
MarvelArcadeEnemyHPResult marvel_arcade_compute_boss_entry_hp(
    const MarvelArcadeEnemyHPOps *, bool authority,
    MarvelArcadeEnemyHPMode, MarvelBossExtraPlayerHP);

typedef struct {
    int32_t hand_hp, extra_player_hp;
    int32_t hand_start_armor, extra_player_armor;
} MarvelMasterMoldHandHP;

/* Actual MasterMold.UpdateHandMaxHP after admitted setup/reset/retreat;
 * uses authored owner defaults each call, no generic boss invocation. */
MarvelArcadeEnemyHPResult marvel_arcade_reset_hand_hp(
    const MarvelArcadeEnemyHPOps *, MarvelArcadeEnemyHPMode, MarvelMasterMoldHandHP);

#endif
