#include "marvel_player_health_reset.h"

bool marvel_reset_player_health(const MarvelPlayerHealthResetOps *ops, MarvelHeroIdentity actor)
{
    MarvelHealthStatIdentity owner = 0;
    return ops && actor && ops->get_attached_health_stat && ops->set_min_hp &&
           ops->get_attached_health_stat(ops->ctx, actor, &owner) && owner &&
           ops->set_min_hp(ops->ctx, owner, 0);
}
