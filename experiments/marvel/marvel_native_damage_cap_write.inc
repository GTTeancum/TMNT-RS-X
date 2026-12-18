/* Optional Marvel-only splice, deliberately not included by the native tree.
 * Include after native combat.h is visible if the actual product route, typed
 * damage provider and virtual Hurt have been bound. Only the base
 * InternalHurt-owned local DamageInfo copy belongs here; never DamageInfo
 * on the attacker, AttackResult.damage or a pointer retained by a listener. */
#include "marvel_no_ko_cap.h"

static inline void marvel_native_damage_cap_write(DamageInfo *local_hit,
    MarvelNoKOCapWrite write)
{
    if(write.set_player_override) {
        local_hit->hasDamagePlayer=true;
        local_hit->damagePlayer=write.raw_value;
    } else {
        local_hit->damage=write.raw_value;
    }
}
