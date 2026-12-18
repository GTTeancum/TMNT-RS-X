#include "bug_attack_finish.h"
#include <math.h>

bool marvel_bug_finish_terminal(const MarvelBugFinishOps *ops,void *ctx)
{
    MarvelBugFinishSample s;
    if (!ops || !ops->read || !ops->change_state || !ops->read(ctx,&s) ||
        !s.ordinary_local || s.grudge_reaction_active)
        return false;
    if (!s.authority)
        return ops->change_state(ctx,MARVEL_BUG_FINISH_IDLE);
    if (!ops->zero_current_step || !ops->zero_current_step(ctx))
        return false;
    if (s.spawn_attack && (!ops->clear_spawn_attack || !ops->clear_spawn_attack(ctx)))
        return false;
    if (!isfinite(s.movement_cooldown))
        return false;
    if (s.movement_cooldown>0.0f &&
        (!ops->set_target_null || !ops->set_target_null(ctx,true)))
        return false;
    if (!ops->read(ctx,&s))
        return false;
    if (s.has_slot && s.slot_ring_has_token &&
        (!ops->release_actual_ring_token || !ops->release_actual_ring_token(ctx,true)))
        return false;
    if (!ops->release_current_slot || !ops->release_current_slot(ctx) ||
        !ops->read(ctx,&s))
        return false;
    if (!s.has_target || (!s.on_ground && !s.flying && !s.pit_treated_as_floor))
        return ops->change_state(ctx,MARVEL_BUG_FINISH_IDLE);
    return ops->change_state(ctx,s.has_slot?MARVEL_BUG_FINISH_SEEK:MARVEL_BUG_FINISH_ROAM);
}
