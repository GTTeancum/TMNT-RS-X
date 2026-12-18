#include "bug_base_attack.h"
#include <math.h>

bool marvel_bug_base_attack_dispatch(const MarvelBaseAttackOps *ops,void *ctx,
                                     MarvelBaseAttackEvent ev,float dt)
{
    MarvelBaseAttackFrame now;
    if (!ops || !ops->read || !isfinite(dt) || dt<0.0f ||
        !ops->read(ctx,&now))
        return false;
    switch (ev) {
    case MARVEL_BASE_ATTACK_ENTER:
        if (now.current_is_enemy_stats) {
            if (now.change_target_on_start &&
                (!ops->update_target || !ops->update_target(ctx)))
                return false;
            /* Face reads the target after the possible replacement, not
             * the target present in the original Enter snapshot. */
            if (now.face_target &&
                (!ops->face_current_target || !ops->face_current_target(ctx)))
                return false;
        }
        return ops->start_current_attack && ops->set_interrupted &&
               ops->start_current_attack(ctx,false,0,true,true) &&
               ops->set_interrupted(ctx,true);
    case MARVEL_BASE_ATTACK_TICK: {
        bool finished=false;
        if (now.fsm_changed)
            return true;
        if (!ops->update_attack || !ops->update_attack(ctx,dt,0,&finished))
            return false;
        return !finished ||
               (ops->set_interrupted && ops->finish_attack &&
                ops->set_interrupted(ctx,false) && ops->finish_attack(ctx));
    }
    case MARVEL_BASE_ATTACK_EXIT:
        return ops->stop_attack &&
               ops->stop_attack(ctx,now.next_is_attack || now.next_delay_open ||
                                     now.next_hop_open);
    }
    return false;
}
