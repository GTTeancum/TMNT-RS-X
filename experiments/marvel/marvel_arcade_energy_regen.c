#include "marvel_arcade_energy_regen.h"

static int32_t signed_i4(uint32_t n)
{
    return n <= INT32_MAX ? (int32_t)n : (int32_t)((int64_t)n - INT64_C(4294967296));
}

bool marvel_arcade_do_energy_regen(const MarvelArcadeEnergyRegenOps *o, float dt)
{
    bool hard_focus, enabled, concentration;
    uint64_t slot;

    if (!o || !o->hard_focus_active || !o->current_hero_slot ||
        !o->regen_ammo || !o->hard_focus_active(o->actor, &hard_focus))
        return false;
    if (hard_focus &&
        (!o->health_regen_enabled || !o->health_regen_enabled(o->actor, &enabled)))
        return false;

    if (!hard_focus || enabled) {
        float timer, interval;

        if (!o->hero_timer_get || !o->hero_timer_set || !o->health_regen_enabled ||
            !o->current_hero_slot(o->actor, &slot) ||
            !o->hero_timer_get(o->actor, slot, &timer) ||
            !o->hero_timer_set(o->actor, slot, timer + dt) ||
            !o->health_regen_enabled(o->actor, &enabled))
            return false;
        if (enabled) {
            if (!o->character_health_regen_interval ||
                !o->character_health_regen_interval(o->actor, &interval))
                return false;
        } else if (!o->authored_energy_regen_interval ||
                   !o->authored_energy_regen_interval(o->actor, &interval)) {
            return false;
        }

        if (!o->hero_timer_get(o->actor, slot, &timer))
            return false;
        if (timer >= interval) {
            int32_t amount, energy, multiplier;

            if (!o->health_regen_enabled(o->actor, &enabled))
                return false;
            if (enabled) {
                if (!o->character_health_regen_amount ||
                    !o->character_health_regen_amount(o->actor, &amount))
                    return false;
            } else if (!o->duo_energy_regen_amount ||
                       !o->duo_energy_regen_amount(o->actor, &amount)) {
                return false;
            }

            if (!o->concentration_active ||
                !o->concentration_active(o->actor, &concentration))
                return false;
            if (concentration) {
                if (!o->authored_concentration_multiplier ||
                    !o->authored_concentration_multiplier(o->actor, &multiplier))
                    return false;
                amount = signed_i4((uint32_t)amount * (uint32_t)multiplier);
            }
            if (!o->player_energy_get || !o->player_energy_set ||
                !o->player_energy_get(o->actor, &energy) ||
                !o->player_energy_set(o->actor, signed_i4((uint32_t)energy + (uint32_t)amount)) ||
                !o->hero_timer_set(o->actor, slot, 0.0f))
                return false;
        }
    }

    /* Existing Player.Energy setter can send events inline. The original
     * ammo work obtains CurrentHeroInfo again, not from the old timer slot. */
    return o->current_hero_slot(o->actor, &slot) && o->regen_ammo(o->actor, dt, slot);
}
