#ifndef MARVEL_OBJECTIVE_RECORD_VIEW_H
#define MARVEL_OBJECTIVE_RECORD_VIEW_H

#include "marvel_extension_records.h"
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

typedef struct MarvelExtBytes { const uint8_t *data; size_t size; } MarvelExtBytes;

/* Loader-owned, already normalized tables. Selected stage owns lifetime. */
typedef struct MarvelExtObjectiveResources {
    MarvelExtBytes text;
    const MarvelExtAttackRef *attacks;
    size_t attack_count;
    const MarvelExtText *targets;
    size_t target_count;
} MarvelExtObjectiveResources;

static inline bool marvel_ext_id_equal(MarvelExtId a,MarvelExtId b)
{
    return memcmp(a.bytes,b.bytes,sizeof a.bytes)==0;
}

static inline bool marvel_ext_text_at(MarvelExtBytes pool,MarvelExtText span,MarvelExtBytes *out)
{
    if(!out||(!pool.data&&pool.size)) return false;
    if(!span.length) {
        if(span.offset) return false;
        *out=(MarvelExtBytes){0};
        return true;
    }
    if(span.offset>pool.size||span.length>pool.size-span.offset) return false;
    *out=(MarvelExtBytes){pool.data+span.offset,span.length};
    return true;
}

static inline bool marvel_ext_objective_range(MarvelExtRows rows,size_t count)
{
    return rows.first<=count&&rows.count<=count-rows.first;
}

/* Expose only the final effective AttackStats GUID to the policy, not the
 * earlier indexed half of CharacterAttackInfo. No serialization occurs here. */
static inline bool marvel_ext_objective_attack_at(const MarvelExtObjectiveResources *r,
    MarvelExtRows rows,size_t i,MarvelExtId *out)
{
    if(!r||!out||!r->attacks||!marvel_ext_objective_range(rows,r->attack_count)||i>=rows.count)
        return false;
    *out=r->attacks[(size_t)rows.first+i].attack_stats_id;
    return true;
}

static inline bool marvel_ext_objective_target_at(const MarvelExtObjectiveResources *r,
    MarvelExtRows rows,size_t i,MarvelExtBytes *out)
{
    if(!r||!r->targets||!marvel_ext_objective_range(rows,r->target_count)||i>=rows.count)
        return false;
    return marvel_ext_text_at(r->text,r->targets[(size_t)rows.first+i],out);
}

#endif
