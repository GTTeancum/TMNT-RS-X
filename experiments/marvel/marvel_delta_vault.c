#include "marvel_delta_vault.h"
#include <string.h>
#include <limits.h>

enum { MARVEL_RANK_REWARD_COSMIC_CUBE=1 };

static bool has_pickup_definition(const MarvelVaultCatalog *c,const char *id)
{
    for(size_t i=0;i<c->pickup_count;++i)
        if(c->pickup_ids[i]&&!strcmp(c->pickup_ids[i],id)) return true;
    return false;
}

static bool has_vault_definition(const MarvelVaultCatalog *c,const SaveGuid *id)
{
    for(size_t i=0;i<c->vault_item_count;++i)
        if(!memcmp(c->vault_item_ids[i].b,id->b,sizeof id->b)) return true;
    return false;
}

bool marvel_vault_after_pickup(const MarvelVaultCatalog *c,const MarvelVaultView *s,const char *id)
{
    if(!s) return true;
    if(!c||!id||(c->pickup_count&&!c->pickup_ids)||!s->has_collected||
       !s->save_collected||!s->increment_stat) return false;
    bool have;
    if(!s->has_collected(s->owner,id,&have)) return false;
    if(have) return true;
    if(*id&&has_pickup_definition(c,id)&&!s->save_collected(s->owner,id)) return false;
    /* Original ApplyPickupEffect increments after calling AddCosmicCube.
     * AddCosmicCube returning without inserting an ID is not a new gate. */
    return s->increment_stat(s->owner,MARVEL_VAULT_STAT_CUBE_COLLECTED,1.f);
}

bool marvel_vault_item_is_unlocked(const MarvelVaultView *s,const SaveGuid *id,bool cheat,bool *out)
{
    if(!out) return false;
    if(cheat){*out=true;return true;}
    return s&&id&&s->has_item&&s->has_item(s->owner,id,out);
}

bool marvel_vault_unlock_item(const MarvelVaultCatalog *c,const MarvelVaultView *s,const SaveGuid *id,
                              bool count_stat)
{
    if(!c||!s||!id||(c->vault_item_count&&!c->vault_item_ids)||
       !s->has_item||!s->save_item||(count_stat&&!s->increment_stat)) return false;
    bool have;
    if(!s->has_item(s->owner,id,&have)) return false;
    if(have||!has_vault_definition(c,id)) return true;
    return s->save_item(s->owner,id)&&
           (!count_stat||s->increment_stat(s->owner,MARVEL_VAULT_STAT_ITEM_UNLOCKED,1.f));
}

bool marvel_vault_read_balance(const MarvelVaultCatalog *c,const MarvelVaultView *s,int32_t rank,
                               bool cheat,MarvelVaultBalance *out)
{
    if(!c||!s||!out||!s->count_items||(!cheat&&!s->count_collected)) return false;
    size_t earned,spent;
    if(cheat) earned=c->vault_item_count;
    else {
        if(rank>0&&((size_t)rank>c->rank_reward_count||!c->rank_rewards)) return false;
        if(!s->count_collected(s->owner,&earned)) return false;
        for(int32_t i=0;i<rank;++i)
            if(c->rank_rewards[i]==MARVEL_RANK_REWARD_COSMIC_CUBE){
                if(earned==SIZE_MAX) return false;
                ++earned;
            }
    }
    if(!s->count_items(s->owner,&spent)) return false;
    *out=(MarvelVaultBalance){.earned=earned,.spent=spent,
        .available=earned>spent?earned-spent:0};
    return true;
}


bool marvel_vault_team_rank(const MarvelVaultCatalog *c,int32_t xp,int32_t *out)
{
    if(!c||!out||c->rank_reward_count>INT32_MAX||
       (c->rank_reward_count&&!c->rank_xp)) return false;
    size_t i=0;
    while(i<c->rank_reward_count&&xp>=c->rank_xp[i]) ++i;
    *out=(int32_t)i;
    return true;
}

bool marvel_vault_hold_reached(bool triggered,bool active,const MarvelVaultBalance *b,float held)
{
    return triggered&&active&&b&&b->available>0&&held>1.f;
}
