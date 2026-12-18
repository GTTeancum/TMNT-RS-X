#include "marvel_hero_roster_lookup.h"

bool marvel_resolve_retained_fixed_hero(void *provider, MarvelHeroSlotRef ref, MarvelHeroIdentity *out)
{
    const MarvelHeroRosterLookup *ops = provider;
    MarvelHeroIdentity list = 0, record = 0, owner = 0;
    if (!ops || !out || !ref.seat || !ops->read_retained_hero_list || !ops->read_fixed_record_at ||
        !ops->read_record_owner || !ops->read_retained_hero_list(ops->ctx, ref.seat, &list) || !list ||
        !ops->read_fixed_record_at(ops->ctx, list, ref.index, &record) || !record ||
        !ops->read_record_owner(ops->ctx, record, &owner) || owner != ref.seat)
        return false;
    *out = record;
    return true;
}
