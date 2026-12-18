#include "marvel_player_health_reset.h"
#include <string.h>

bool marvel_reset_player_health(const MarvelPlayerHealthResetOps *ops, MarvelHeroIdentity actor)
{
    MarvelHealthStatIdentity owner = 0;
    return ops && actor && ops->get_attached_health_stat && ops->set_min_hp &&
           ops->get_attached_health_stat(ops->ctx, actor, &owner) && owner &&
           ops->set_min_hp(ops->ctx, owner, 0);
}

bool marvel_health_stage_data_is_prologue(const uint8_t *name, size_t length)
{
    static const char raw_name[] = "Prologue";
    return name && length == sizeof raw_name - 1 && !memcmp(name, raw_name, length);
}

int32_t marvel_health_slot_clamp(int32_t hp, int32_t floor, int32_t max_hp)
{
    if (max_hp < floor) max_hp = floor;
    return hp < floor ? floor : hp > max_hp ? max_hp : hp;
}
