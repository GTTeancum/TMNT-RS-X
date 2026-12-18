#include "marvel_result_xp.h"

#include <limits.h>

static int32_t add_unchecked(int32_t x,int32_t y)
{
    const uint32_t u=(uint32_t)x+(uint32_t)y;
    return u<=(uint32_t)INT32_MAX?(int32_t)u:INT32_MIN+(int32_t)(u-UINT32_C(0x80000000));
}

bool marvel_result_apply_xp(const MarvelResultXpOps *o,const MarvelXpResultRow *rows,size_t count)
{
    if (!o||(count&&!rows)||!o->resolve_registered_player||!o->resolve_saved_hero||
        !o->read_total_xp||!o->set_total_xp||!o->resolve_save||
        !o->update_hero_maxed_achievement||!o->update_team_level_achievement)
        return false;
    for (size_t i=0;i<count;++i) {
        MarvelResultIdentity seat=0;
        if (!o->resolve_registered_player(o->ctx,rows[i].player_id,&seat)) return false;
        if (!seat) continue;
        const int32_t grant=add_unchecked(rows[i].best_combo,rows[i].score);
        for (unsigned slot=0;slot<2;++slot) {
            MarvelResultIdentity hero=0;
            if (!o->resolve_saved_hero(o->ctx,seat,slot,&hero)) return false;
            if (hero) {
                int32_t prior;
                if (!o->read_total_xp(o->ctx,hero,&prior)||
                    !o->set_total_xp(o->ctx,hero,add_unchecked(prior,grant))) return false;
            }
        }
    }
    /* GameInfo.ProcessMessage's second enumeration, after all grants;
     * do not interleave achievement calculations with each seat's write. */
    for (size_t i=0;i<count;++i) {
        MarvelResultIdentity seat=0,save=0;
        if (!o->resolve_registered_player(o->ctx,rows[i].player_id,&seat)) return false;
        if (!seat) continue;
        if (!o->resolve_save(o->ctx,seat,&save)||
            !o->update_hero_maxed_achievement(o->ctx,save)||
            !o->update_team_level_achievement(o->ctx,save)) return false;
    }
    return true;
}
