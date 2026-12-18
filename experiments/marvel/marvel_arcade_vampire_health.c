#include "marvel_arcade_vampire_health.h"

#include <limits.h>

MarvelArcadeHealthPlan marvel_arcade_plan_health_tick(MarvelArcadeHealthPhase f)
{
    MarvelArcadeHealthPlan plan = { MARVEL_HEALTH_SKIP, MARVEL_HEALTH_SKIP };
    if (!f.current_hero_and_character_present || f.current_hero_hp <= 0)
        return plan;

    const bool vampire = f.arcade_mode && f.active_vampire > 0;
    const bool no_refill = f.arcade_mode && f.active_no_refill > 0;
    if (f.current_typed_adapter &&
        (f.in_combat || (vampire && !f.current_cutscene && !f.doing_room_exit))) {
        if (vampire)
            plan.current = MARVEL_HEALTH_VAMPIRE_DRAIN;
        else if (!no_refill)
            plan.current = MARVEL_HEALTH_DELEGATE_RECOVERY;
    }
    if (!vampire && !no_refill && f.inactive_reserve_typed_adapter)
        plan.reserve = MARVEL_HEALTH_DELEGATE_RECOVERY;
    return plan;
}

MarvelVampirePulseResult marvel_arcade_tick_vampire_drain(
    float *elapsed, float dt, MarvelVampireDrainSettings settings,
    const MarvelVampireHPBinding *hp)
{
    if (!elapsed || !hp || !hp->read_hp || !hp->write_hp)
        return MARVEL_VAMPIRE_UNAVAILABLE;
    int32_t before;
    if (!hp->read_hp(hp->context, &before))
        return MARVEL_VAMPIRE_UNAVAILABLE;
    if (before <= 1)
        return MARVEL_VAMPIRE_NO_PULSE;
    *elapsed += dt;
    if (!(*elapsed >= settings.hp_loss_tick_time))
        return MARVEL_VAMPIRE_NO_PULSE;

    *elapsed = 0.0f;
    if (!hp->read_hp(hp->context, &before))
        return MARVEL_VAMPIRE_INCOMPLETE;

    /* Managed unchecked Int32 subtraction; negative signed result falls
     * through max(1, result). Don't invoke signed overflow in C. */
    const uint32_t result = (uint32_t)before - (uint32_t)settings.hp_loss;
    const int32_t requested = result == 0 || result > INT32_MAX ? 1 : (int32_t)result;
    return hp->write_hp(hp->context, requested)
        ? MARVEL_VAMPIRE_PULSE_APPLIED : MARVEL_VAMPIRE_INCOMPLETE;
}
