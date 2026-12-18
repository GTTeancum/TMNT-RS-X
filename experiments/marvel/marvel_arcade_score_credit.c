#include "marvel_arcade_score_credit.h"

static bool score_bucket(int32_t score, int32_t divisor, int32_t *out)
{
    if (!divisor)
        return false;

    /* C casts from out-of-range floats are not defined. Close only the
     * finite representable path, with materialized single precision at
     * the original conv.r4/div edges even on excess-precision backends. */
    volatile float numerator = (float)score;
    volatile float denominator = (float)divisor;
    volatile float quotient = numerator / denominator;
    if (!(quotient >= -2147483648.0f && quotient < 2147483648.0f))
        return false;
    *out = (int32_t)quotient;
    return true;
}

bool marvel_arcade_set_score_with_credit(
    const MarvelArcadeScoreCreditOps *o, int32_t proposed)
{
    bool admitted, arcade, authority;
    int32_t old, stored, divisor, previous_bucket, proposed_bucket, count;

    if (!o || !o->has_current_typed_save ||
        !o->has_current_typed_save(o->actor, &admitted))
        return false;
    if (!admitted)
        return true;

    if (!o->read_seat_score || !o->write_seat_score || !o->is_arcade_mode ||
        !o->read_seat_score(o->actor, &old))
        return false;
    stored = proposed < 0 ? 0 : proposed > 999999 ? 999999 : proposed;
    if (!o->write_seat_score(o->actor, stored) ||
        !o->is_arcade_mode(o->actor, &arcade))
        return false;
    if (!arcade)
        return true;

    if (!o->authored_score_for_continue ||
        !o->authored_score_for_continue(o->actor, &divisor) ||
        !score_bucket(old, divisor, &previous_bucket) ||
        !o->authored_score_for_continue(o->actor, &divisor) ||
        !score_bucket(proposed, divisor, &proposed_bucket))
        return false;
    if (proposed_bucket <= previous_bucket)
        return true;

    if (!o->has_actor_authority || !o->has_actor_authority(o->actor, &authority))
        return false;
    if (!authority)
        return true;

    if (!o->read_effective_continues || !o->write_requested_continues ||
        !o->publish_continues_from_actor ||
        !o->read_effective_continues(o->actor, &count))
        return false;
    count = count == INT32_MAX ? INT32_MIN : count + 1;
    return o->write_requested_continues(o->actor, count) &&
           o->read_effective_continues(o->actor, &count) &&
           o->publish_continues_from_actor(o->actor, count);
}
