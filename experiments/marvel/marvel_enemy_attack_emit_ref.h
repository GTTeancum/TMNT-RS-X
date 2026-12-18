#ifndef MARVEL_ENEMY_ATTACK_EMIT_REF_H
#define MARVEL_ENEMY_ATTACK_EMIT_REF_H

#include "marvel_attack_lineage_verify.h"
#include "marvel_enemy_attack_occurrence_prep.h"

typedef struct MarvelEnemyAttackEmitRef {
    size_t object_ordinal,enemy_ordinal;
    MarvelEnemyAttackListFamily family;
    size_t settings_ordinal;
    uint8_t step_ordinal;
    size_t emitted_attack_ordinal;
} MarvelEnemyAttackEmitRef;

typedef struct MarvelEnemyAttackEmitOps {
    void *ctx;
    /* Real ordinary object + Enemy append transaction only. Must verify
     * that the actual accepted typed source emitted both rows and that this
     * precise settings/list/step occurrence is from that source, not a
     * caller-created projection. Bind all borrowed owners to the same
     * transaction; pooled or superseded origins return false. */
    bool (*observe_enemy_occurrence_append)(void *,const void *level_emitter,
        const void *attack_emitter,const void *catalog,
        const MarvelEnemyAttackOccurrence *,size_t *object_ordinal,size_t *enemy_ordinal);
} MarvelEnemyAttackEmitOps;

/* Product-only in-process direct reference routing at prep emission.
 * Uses the existing attack emitter's completed catalog and append relation.
 * Does not serialize, change a LvlEnemy slot, or validate native mounted
 * rows (the existing lineage mount remains mandatory for that). Deferred
 * caller owns publish/abort in the level transaction. No default provider. */
bool marvel_enemy_attack_resolve_emitted_ref(const MarvelEnemyAttackEmitOps *,
    const void *level_emitter,const MarvelAttackLineageOps *,const void *attack_emitter,
    const MarvelEnemyAttackOccurrence *,MarvelEnemyAttackEmitRef *);

#endif
