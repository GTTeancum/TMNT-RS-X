#include "stock_single_hit_history.h"

void marvel_stock_attack_ids_init(MarvelStockAttackIDs *g)
{
    g->next=1;
}

bool marvel_stock_attack_next_id(MarvelStockAttackIDs *g,uint32_t *out)
{
    if (!g || !out || !g->next || g->next>=UINT32_C(2147483646))
        return false;
    *out=g->next++;
    if (g->next==UINT32_C(2147483646))
        g->next=1;
    return true;
}

void marvel_stock_victim_hit_reset(MarvelStockHitHistory *s)
{
    s->count=0;
}

static bool valid(const MarvelStockHitHistory *s)
{
    return s && s->count<=s->capacity && (s->actual_victim_ids || !s->capacity);
}

static bool saw(const MarvelStockHitHistory *s,uint32_t id)
{
    for (size_t i=0;i<s->count;++i)
        if (s->actual_victim_ids[i]==id) return true;
    return false;
}

bool marvel_stock_ignore_single_hit(const MarvelStockHitHistory *s,
                                   MarvelStockHitInput a,bool *ignore)
{
    if (!valid(s) || !ignore || !a.ordinary_single_hit)
        return false;
    *ignore=!a.attack_id || saw(s,a.attack_id) ||
            (a.owner_exists && !a.owner_can_hit_new_victim);
    return true;
}

bool marvel_stock_mark_single_hit(MarvelStockHitHistory *s,MarvelStockHitInput a)
{
    if (!valid(s) || !a.ordinary_single_hit)
        return false;
    if (!a.attack_id || saw(s,a.attack_id))
        return true;
    if (s->count==s->capacity)
        return false; /* No eviction substituted for the source history. */
    s->actual_victim_ids[s->count++]=a.attack_id;
    return true;
}
