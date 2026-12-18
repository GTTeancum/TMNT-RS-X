#ifndef MARVEL_ATTACK_LINEAGE_VERIFY_H
#define MARVEL_ATTACK_LINEAGE_VERIFY_H

#include "cooked_attack_list.h"

/* Internal verification views, not emitted/serialized records. No live
 * default providers. An actual emitter/loader must supply each observation. */
typedef struct MarvelAttackLineageKey {
    MarvelCookedGuid final_id;
    MarvelCookedAttackClass authored_class;
} MarvelAttackLineageKey;

typedef struct MarvelAttackEmissionObservation {
    size_t source_ordinal,emitted_ordinal;
    MarvelAttackLineageKey source;
} MarvelAttackEmissionObservation;

typedef enum MarvelAttackLineageRoute {
    MARVEL_ATTACK_LINEAGE_NOT_SELECTED,
    MARVEL_ATTACK_LINEAGE_SELECTED_TYPED,
    MARVEL_ATTACK_LINEAGE_UNKNOWN
} MarvelAttackLineageRoute;

typedef enum MarvelAttackLineageResult {
    MARVEL_ATTACK_LINEAGE_OK,
    MARVEL_ATTACK_LINEAGE_IGNORED,
    MARVEL_ATTACK_LINEAGE_UNSUPPORTED,
    MARVEL_ATTACK_LINEAGE_UNAVAILABLE,
    MARVEL_ATTACK_LINEAGE_REJECTED
} MarvelAttackLineageResult;

typedef struct MarvelAttackLineageOps {
    void *ctx;
    /* Existing exact typed producer's completed blob and actual catalog it
     * consumed. Must be from one original row-emission transaction. */
    bool (*read_emitted_pack)(void *,const void *emitter,MarvelCookedBytes *,const void **catalog);
    /* Native loader's actual retained blob and registered AttackList count.
     * Do not reread a filename or construct a parallel array for this. */
    bool (*read_mounted_pack)(void *,const void *mounted_list,MarvelCookedBytes *,size_t *rows);
    /* Must use the complete validated typed source/EOF, not a row fragment. */
    bool (*read_validated_catalog_count)(void *,const void *catalog,size_t *);
    bool (*read_source_row)(void *,const void *catalog,size_t source_ordinal,MarvelAttackLineageKey *);
    /* Same final-GUID lookup without a proposed class filter; report if
     * only one source row could match. First-match ambiguity is deliberately
     * not supported by this proof, not changed in the managed resolver. */
    bool (*resolve_final_source)(void *,const void *catalog,MarvelCookedGuid,size_t *first,bool *unique);
    /* From the real append relation, not inferred at load from names,
     * ordinals alone or a digest. Emitter must own bounds and transaction. */
    bool (*read_emitted_row)(void *,const void *emitter,size_t emitted_ordinal,MarvelAttackEmissionObservation *);
    /* Reverse direction of that same real append relation. This verifier
     * does not admit multiple native rows for one mutable source object. */
    bool (*resolve_emitted_source)(void *,const void *emitter,size_t source_ordinal,
        size_t *emitted_ordinal,bool *unique);
    /* Read actual mounted AttackStats class and explicitly match by proven
     * semantic class translation. No integer equality across enums. */
    bool (*class_matches)(void *,const void *actual_native_row,MarvelCookedAttackClass,bool *);
} MarvelAttackLineageOps;

/* Borrowed mount proof. Keep only in the product loader while all referenced
 * owners, bytes and ops are retained and immutable for this generation.
 * Do not construct this by hand or reuse after release/remount. */
typedef struct MarvelAttackLineageMount {
    const MarvelAttackLineageOps *ops;
    const void *emitter,*mounted_list,*catalog;
    MarvelCookedBytes mounted_pack;
    size_t native_rows,source_rows;
} MarvelAttackLineageMount;

/* At the product mount boundary, once: compare actual emitted and mounted
 * blob bytes with exact existing TATK extent. Does not enable any attack
 * and doesn't publish a mapping. Output untouched on failure. */
MarvelAttackLineageResult marvel_attack_lineage_mount(MarvelAttackLineageRoute,
    const void *emitter,const void *mounted_list,const MarvelAttackLineageOps *,MarvelAttackLineageMount *);

/* At binding time for an actual row already selected via native AttackList.
 * The supplied pointer should be obtained from its real native owner.
 * On success expose only its exact source key; no damage type clone/state. */
MarvelAttackLineageResult marvel_attack_lineage_verify_row(const MarvelAttackLineageMount *,
    size_t emitted_ordinal,const void *actual_native_row,MarvelAttackLineageKey *);

#endif
