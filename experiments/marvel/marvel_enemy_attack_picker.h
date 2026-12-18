#ifndef MARVEL_ENEMY_ATTACK_PICKER_H
#define MARVEL_ENEMY_ATTACK_PICKER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct MarvelEnemyAttackChoice {
    const void *settings; /* actual live selected settings object, not AttackStats */
    int32_t effective_chance;
} MarvelEnemyAttackChoice;

typedef enum MarvelEnemyAttackPickResult {
    MARVEL_ENEMY_ATTACK_PICK_UNAVAILABLE,
    MARVEL_ENEMY_ATTACK_PICK_EMPTY,
    MARVEL_ENEMY_ATTACK_PICK_SELECTED
} MarvelEnemyAttackPickResult;

typedef struct MarvelEnemyAttackPickerOps {
    void *ctx;
    /* Current actor's real ordered Settings counts and fresh filters.
     * consider returns false for unavailable provenance, true with
     * eligible=false for IsAttackValid's nonzero reject. Its valid
     * result is the exact signed effectiveChance, even when <=0 after
     * modifiers. It must use actual paired per-entry instance clocks,
     * typed setting, target, body, and exact actor virtual modifiers. */
    bool (*count)(void *,bool ranged,size_t *);
    bool (*consider)(void *,bool ranged,size_t ordinal,int32_t reaction,
                     bool check_depth,bool *eligible,MarvelEnemyAttackChoice *);
    /* A single request on the owning playfield RNG, ParisMath inclusive
     * integer contract. Not a new seed/stream, nor floating draw directly. */
    bool (*rand_inclusive)(void *,int32_t low,int32_t high,int32_t *);
} MarvelEnemyAttackPickerOps;

/* Ordinary proven bounded GetRandomAttack leaf. category_bits are source
 * melee=2/ranged=4, already selected by the real caller (which may itself
 * have consumed RNG). Reuses actor-owned temporary choice storage. Does
 * not own readiness, prior choice, commitment, timer writes, ring effects
 * or delay draws. Returns NULL on valid empty; leaves result unchanged
 * on unavailable. Settings pointer is borrowed for this immediate call. */
MarvelEnemyAttackPickResult marvel_enemy_attack_pick_fresh(
    const MarvelEnemyAttackPickerOps *,uint8_t category_bits,int32_t reaction,
    bool check_depth,MarvelEnemyAttackChoice *scratch,size_t scratch_count,
    const void **result);

#endif
