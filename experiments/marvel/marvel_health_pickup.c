#include "marvel_health_pickup.h"

static bool below_hp_cap(const MarvelHealthPickupOps *o, uint64_t actor, bool *below)
{
    int32_t hp, cap;

    if (!o->read_hp || !o->read_max_hp || !o->read_hp(o->owner, actor, &hp) ||
        !o->read_max_hp(o->owner, actor, &cap))
        return false;
    *below = hp < cap;
    return true;
}

bool marvel_health_pickup_can(const MarvelHealthPickup *p, const MarvelHealthPickupOps *o,
                            uint64_t collector, bool *can_pick_up)
{
    bool dead, below;
    uint64_t actor;
    int32_t hp, cap;

    if (!p || !o || !collector || !can_pick_up || !o->is_dead ||
        !o->is_dead(o->owner, collector, &dead))
        return false;
    if (dead) {
        *can_pick_up = false;
        return true;
    }
    if (!below_hp_cap(o, collector, &below))
        return false;
    if (below) {
        *can_pick_up = true;
        return true;
    }
    /* Each operand resolves SecondaryPlayer independently in stock. */
    if (!o->read_secondary_player ||
        !o->read_secondary_player(o->owner, collector, &actor) || !actor ||
        !o->read_hp(o->owner, actor, &hp) ||
        !o->read_secondary_player(o->owner, collector, &actor) || !actor ||
        !o->read_max_hp(o->owner, actor, &cap))
        return false;
    if (hp < cap) {
        *can_pick_up = true;
        return true;
    }
    if (p->revive_amount > 0 && p->apply_to_inactive) {
        if (!o->read_alternate_hero_slot_hp ||
            !o->read_alternate_hero_slot_hp(o->owner, collector, &hp))
            return false;
        *can_pick_up = hp == 0;
        return true;
    }
    *can_pick_up = false;
    return true;
}

bool marvel_health_pickup_apply(const MarvelHealthPickup *p, const MarvelHealthPickupOps *o,
                              uint64_t collector, uint64_t captured_secondary)
{
    bool dead, may_heal, local, below;
    uint64_t swap_actor;

    if (!p || !o || !collector || !o->is_dead || !o->is_dead(o->owner, collector, &dead))
        return false;
    may_heal = !dead;
    if (dead && p->revive_amount > 0) {
        if (!o->read_swapping_player ||
            !o->read_swapping_player(o->owner, collector, &swap_actor) || !swap_actor ||
            !o->is_dead(o->owner, swap_actor, &dead))
            return false;
        may_heal = !dead;
    }
    if (may_heal) {
        if (!o->is_local_player || !o->is_local_player(o->owner, collector, &local))
            return false;
        if (local) {
            if (!below_hp_cap(o, collector, &below))
                return false;
            if (below) {
                if (!o->character_heal || !o->play_native_heal_fx ||
                    !o->is_dead(o->owner, collector, &dead) ||
                    !o->character_heal(o->owner, collector,
                                       dead ? p->revive_amount : p->heal_amount) ||
                    !o->play_native_heal_fx(o->owner, collector))
                    return false;
                if (dead && (!o->play_revive_sound || !o->play_revive_sound(o->owner, collector)))
                    return false;
            }
        }
    }

    if (!p->apply_to_inactive || !captured_secondary)
        return true;
    if (!o->is_dead(o->owner, captured_secondary, &dead))
        return false;
    if (dead) {
        if (p->revive_amount <= 0)
            return true;
        if (!o->is_dead(o->owner, collector, &dead))
            return false;
        if (dead)
            return true;
    }
    if (!below_hp_cap(o, captured_secondary, &below))
        return false;
    if (!below)
        return true;
    if (!o->character_heal || !o->is_dead(o->owner, captured_secondary, &dead) ||
        !o->character_heal(o->owner, captured_secondary,
                           dead ? p->revive_amount : p->heal_amount))
        return false;
    return !dead || (o->play_revive_inactive_sound &&
                     o->play_revive_inactive_sound(o->owner, collector));
}

bool marvel_health_pickup_sound(const MarvelHealthPickup *p, const MarvelHealthPickupOps *o,
                               uint64_t collector)
{
    return p && o && collector &&
           (!p->play_heal_vo || (o->play_heal_vo && o->play_heal_vo(o->owner, collector)));
}
