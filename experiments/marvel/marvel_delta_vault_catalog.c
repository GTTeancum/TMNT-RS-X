#include "marvel_delta_vault_catalog.h"
#include <string.h>

enum { PICKUPS,ITEMS,REWARDS,LISTS };

static int which(const char *name)
{
    if(!strcmp(name,"CosmicCubePickups")) return PICKUPS;
    if(!strcmp(name,"CosmicVaultItems")) return ITEMS;
    if(!strcmp(name,"TeamRanks")) return REWARDS;
    return -1;
}

bool marvel_vault_catalog_field(MarvelVaultCatalogStage *s,const MarvelCookedGlobalField *f)
{
    if(!s||!f||!f->owner||!f->name) return false;
    if(!f->list){
        if(strcmp(f->owner,"GameSettings")||f->kind!=MARVEL_GLOBAL_LIST_COUNT) return true;
        const int k=which(f->name);
        if(k<0) return true;
        const size_t max[LISTS]={s->pickup_max,s->item_max,s->reward_max};
        if(s->count_seen[k]||f->u.count>max[k]) return false;
        s->want[k]=f->u.count;
        s->count_seen[k]=true;
        return true;
    }
    const int k=which(f->list);
    if(k<0) return true;
    static const char *const owners[LISTS]={"String","CosmicVaultItem","TeamRank"};
    static const char *const fields[LISTS]={"Value","ID","Reward"};
    static const MarvelCookedGlobalKind types[LISTS]={
        MARVEL_GLOBAL_STRING,MARVEL_GLOBAL_GUID,MARVEL_GLOBAL_I32};
    if(k==REWARDS&&!strcmp(f->owner,"TeamRank")&&!strcmp(f->name,"XPRequirement")){
        if(!s->rank_xp||!s->count_seen[k]||f->index!=s->rank_xp_seen||f->index>=s->want[k]||
           f->kind!=MARVEL_GLOBAL_I32||f->width!=1) return false;
        s->rank_xp[f->index]=f->u.ints[0];
        ++s->rank_xp_seen;
        return true;
    }
    if(strcmp(f->owner,owners[k])||strcmp(f->name,fields[k])) return true;
    if(!s->count_seen[k]||f->index!=s->seen[k]||f->index>=s->want[k]||
       f->kind!=types[k]||f->width!=1) return false;
    if(k==PICKUPS){
        MarvelCookedBytes x=f->u.text[0];
        if(!s->pickups||!s->strings||s->bytes_used>=s->strings_max||
           x.size>=s->strings_max-s->bytes_used||
           (x.size&&(!x.data||memchr(x.data,0,x.size)))) return false;
        char *dest=s->strings+s->bytes_used;
        if(x.size) memcpy(dest,x.data,x.size);
        dest[x.size]=0;
        s->pickups[f->index]=dest;
        s->bytes_used+=x.size+1;
    } else if(k==ITEMS){
        if(!s->items) return false;
        memcpy(s->items[f->index].b,f->u.guid[0].identity,sizeof s->items[f->index].b);
    } else {
        if(!s->rewards) return false;
        s->rewards[f->index]=f->u.ints[0];
    }
    ++s->seen[k];
    return true;
}

bool marvel_vault_catalog_finish(const MarvelVaultCatalogStage *s,MarvelCookedGameSettingsResult eof,
                                 MarvelVaultCatalog *out)
{
    if(!s||!out||eof!=MARVEL_GAME_SETTINGS_OK) return false;
    for(size_t k=0;k<LISTS;++k)
        if(!s->count_seen[k]||s->seen[k]!=s->want[k]) return false;
    if(s->rank_xp_seen!=s->want[REWARDS]) return false;
    *out=(MarvelVaultCatalog){.pickup_ids=s->pickups,.pickup_count=s->seen[PICKUPS],
        .vault_item_ids=s->items,.vault_item_count=s->seen[ITEMS],
        .rank_rewards=s->rewards,.rank_xp=s->rank_xp,.rank_reward_count=s->seen[REWARDS]};
    return true;
}
