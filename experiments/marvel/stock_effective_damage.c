#include "stock_effective_damage.h"
#include <math.h>

bool marvel_stock_effective_damage(MarvelStockDamageNumbers a,MarvelStockEffectiveDamage *out)
{
    if (!out || (a.target_is_player&&a.target_is_enemy))
        return false;
    float damage=(a.target_is_player&&a.use_player_damage_override)?
                  a.player_damage_override:a.damage;
    if (!isfinite(damage))
        return false;
    const float raw=damage;
    MarvelStockEffectiveKind kind=MARVEL_DAMAGE_EFFECT_NORMAL;
    bool multiply_crit=true;

    if (a.target_is_enemy) {
        if (a.enemy_weakness&a.actual_damage_element) {
            kind=MARVEL_DAMAGE_EFFECT_CRITICAL;
            multiply_crit=a.actual_damage_element!=4u;
        }
        if (a.enemy_resistance&a.actual_damage_element)
            kind=MARVEL_DAMAGE_EFFECT_RESISTED;
    }
    if (a.target_is_player) {
        if (!isfinite(a.normal_player_difficulty_multiplier))
            return false;
        damage*=a.normal_player_difficulty_multiplier;
    }
    if (((a.target_is_player||a.target_is_enemy)&&a.target_staggered) ||
        (a.owner_is_player&&a.owner_teamup_bonus))
        kind=MARVEL_DAMAGE_EFFECT_CRITICAL;

    if (kind==MARVEL_DAMAGE_EFFECT_CRITICAL && multiply_crit &&
        !(a.target_is_player&&a.target_immune_to_critical)) {
        if (!isfinite(a.critical_multiplier)) return false;
        damage*=a.critical_multiplier;
    } else if (kind==MARVEL_DAMAGE_EFFECT_RESISTED) {
        if (!isfinite(a.resist_multiplier)) return false;
        damage*=a.resist_multiplier;
    }
    if (!isfinite(damage))
        return false;
    *out=(MarvelStockEffectiveDamage){damage,raw,kind};
    return true;
}
