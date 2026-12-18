#ifndef MARVEL_HERO_ROSTER_LOOKUP_H
#define MARVEL_HERO_ROSTER_LOOKUP_H

#include "marvel_fixed_hero_slot.h"

typedef struct {
    void *ctx;
    /* Actual retained GamePlayerInfo object; not PlayerManager membership,
       current-pad index, actor/cached slot, or persistent save identity. */
    bool (*read_retained_hero_list)(void *, MarvelHeroIdentity participant, MarvelHeroIdentity *);
    bool (*read_fixed_record_at)(void *, MarvelHeroIdentity list, uint32_t fixed_index, MarvelHeroIdentity *);
    bool (*read_record_owner)(void *, MarvelHeroIdentity record, MarvelHeroIdentity *participant);
} MarvelHeroRosterLookup;

/* Signature matches MarvelNativeHealthProvider.resolve_fixed_hero_record
   when provider is this lookup. No allocation, guessing, or state changes. */
bool marvel_resolve_retained_fixed_hero(void *provider, MarvelHeroSlotRef, MarvelHeroIdentity *out);

#endif
