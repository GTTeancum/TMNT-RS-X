#include "marvel_arcade_enemy_speed.h"

bool marvel_arcade_enemy_movement_factor(const MarvelArcadeEnemySpeedOps *ops, float *out)
{
    if (!ops || !out || !ops->character_base_factor || !ops->is_in_strafe_attack ||
        !ops->is_arcade_mode)
        return false;
    void *const owner = ops->owner;
    float factor, scale;
    bool strafe, arcade;
    if (!ops->character_base_factor(owner, &factor) ||
        !ops->is_in_strafe_attack(owner, &strafe))
        return false;
    if (strafe) {
        if (!ops->authored_strafe_factor || !ops->authored_strafe_factor(owner, &scale))
            return false;
        factor *= scale;
    }
    if (!ops->is_arcade_mode(owner, &arcade))
        return false;
    if (arcade) {
        int32_t active;
        if (!ops->active_faster_enemies_value || !ops->active_faster_enemies_value(owner, &active))
            return false;
        if (active > 0) {
            if (!ops->authored_faster_enemies_factor ||
                !ops->authored_faster_enemies_factor(owner, &scale))
                return false;
            factor *= scale;
        }
    }
    *out = factor;
    return true;
}
