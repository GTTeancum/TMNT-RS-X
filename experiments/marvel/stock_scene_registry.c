#include "stock_scene_registry.h"
#include <string.h>

enum { REG_EMPTY,REG_LIVE,REG_REMOVED };

static bool has_value(MarvelCookedGuid id)
{
    for (size_t i=0;i<sizeof id.identity;++i) if (id.identity[i]) return true;
    return false;
}

static size_t bucket(MarvelCookedGuid id,size_t cap)
{
    /* Private table placement is not gameplay order. Layer iteration and
     * group order never enumerate these buckets. */
    uint32_t h=UINT32_C(2166136261);
    for (size_t i=0;i<sizeof id.identity;++i) h=(h^id.identity[i])*UINT32_C(16777619);
    return (size_t)h%cap;
}

bool marvel_stock_scene_registry_reset(MarvelStockSceneRegistry *s,MarvelStockRegistrySlot *slots,size_t cap)
{
    if (!s||!slots||!cap||cap>SIZE_MAX/sizeof *slots) return false;
    memset(slots,0,cap*sizeof *slots);
    *s=(MarvelStockSceneRegistry){slots,cap,0};
    return true;
}

static bool usable(const MarvelStockSceneRegistry *s)
{
    return s&&s->slots&&s->capacity&&s->count<=s->capacity;
}
static bool equal(MarvelCookedGuid a,MarvelCookedGuid b)
{
    return memcmp(a.identity,b.identity,sizeof a.identity)==0;
}

static size_t find(const MarvelStockSceneRegistry *s,MarvelCookedGuid id,size_t *place)
{
    size_t p=bucket(id,s->capacity);
    *place=s->capacity;
    for (size_t i=0;i<s->capacity;++i) {
        const MarvelStockRegistrySlot *slot=&s->slots[p];
        if (slot->state==REG_LIVE&&equal(slot->id,id)) return p;
        if (slot->state!=REG_LIVE&&*place==s->capacity) *place=p;
        if (slot->state==REG_EMPTY) break;
        p=(p+1==s->capacity)?0:p+1;
    }
    return s->capacity;
}

bool marvel_stock_scene_register(MarvelStockSceneRegistry *s,MarvelCookedGuid id,MarvelStage01Id actor)
{
    if (!usable(s)||!actor||!has_value(id)) return false;
    size_t place;
    const size_t p=find(s,id,&place);
    if (p!=s->capacity) return s->slots[p].actor==actor;
    if (place==s->capacity) return false;
    s->slots[place]=(MarvelStockRegistrySlot){id,actor,REG_LIVE};
    ++s->count;
    return true;
}
bool marvel_stock_scene_unregister(MarvelStockSceneRegistry *s,MarvelCookedGuid id,MarvelStage01Id actor)
{
    if (!usable(s)||!actor||!has_value(id)) return false;
    size_t place;
    const size_t p=find(s,id,&place);
    if (p==s->capacity) return true;
    if (s->slots[p].actor!=actor) return false;
    s->slots[p]=(MarvelStockRegistrySlot){.state=REG_REMOVED};
    --s->count;
    return true;
}
bool marvel_stock_scene_unregister_key(MarvelStockSceneRegistry *s,MarvelCookedGuid id)
{
    if (!usable(s)||!has_value(id)) return false;
    size_t place;
    const size_t p=find(s,id,&place);
    if (p==s->capacity) return true;
    s->slots[p]=(MarvelStockRegistrySlot){.state=REG_REMOVED};
    --s->count;
    return true;
}
bool marvel_stock_scene_lookup(const MarvelStockSceneRegistry *s,MarvelCookedGuid id,MarvelStage01Id *out)
{
    if (!usable(s)||!out) return false;
    size_t place;
    const size_t p=find(s,id,&place);
    *out=p==s->capacity?0:s->slots[p].actor;
    return true;
}
