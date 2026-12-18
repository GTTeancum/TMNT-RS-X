#include "stock_character_clock.h"
#include <math.h>

static bool valid(const MarvelStockCharacterClock *c,float dt)
{
    return c&&c->phase&&c->animator_finished&&c->freeze&&c->freeze_ops&&c->quick&&isfinite(dt)&&dt>=0.0f;
}
#define MSC(x) c->phase(c->actor,MSC_##x,dt)

bool marvel_stock_character_pre(const MarvelStockCharacterClock *c,float dt)
{
    return valid(c,dt)&&MSC(FSM_PRE)&&MSC(COMPONENTS_PRE);
}

bool marvel_stock_character_tick(const MarvelStockCharacterClock *c,float dt)
{
    if (!valid(c,dt)||!MSC(SHADOW_VISIBILITY)||!MSC(DRAIN_DELAYED_MESSAGES)||
        !MSC(CAPTURE_PRIOR_GROUND))
        return false;

    /* Shadow toggle and messages can affect live state before these calls.
     * Ground capture uses previous contacts and occurs before updating them. */
    if (c->freeze->timer<=0.0f&&!MSC(TRAIL_UNFROZEN)) return false;
    if (!MSC(TINTED_FLASH)||!MSC(EQUIPMENT_TICK)||!marvel_hurt_clock_tick(c->quick,dt)||
        (c->body&&!marvel_body_update_ground_detection(c->body,dt))||!MSC(COMPONENTS_TICK)||
        !MSC(ANIMATOR_TICK)||(c->animator_finished(c->actor)&&!MSC(ANIMATOR_FINISHED))||
        !MSC(HIT_HISTORY_TICK)||!MSC(FSM_TICK)||
        (c->body&&!MSC(IGNORE_BODY_REPLICATED_ENABLED))||
        !MSC(HEALTH_TICK)||!marvel_stock_freeze_tick(c->freeze,c->freeze_ops,dt))
        return false;
    /* An ordinary local freeze does not skip the FSM by itself. That
     * state's native code decides what to do; the freeze timer is late. */
    return MSC(PUSHBACK_TICK)&&MSC(SHAKE_TICK)&&MSC(SHADOW_TICK)&&MSC(EQUIPMENT_SHADOW_TICK)&&
           MSC(STATUS_TICK)&&MSC(TURNAROUND_TO_IDLE)&&MSC(REPAIR_ARMOR);
}

bool marvel_stock_character_post(const MarvelStockCharacterClock *c,float dt)
{
    if (!valid(c,dt)||!MSC(GAME_OBJECT_POST)||!MSC(FSM_POST)||
        (c->body&&c->body->enabled&&!MSC(POSITION_FROM_BODY))||
        !MSC(OVERLAY_FACING)||!MSC(EQUIPMENT_FACING))
        return false;

    /* Post-state gets this frame's collision before the base clears downward
     * speed. Never push the downward-speed cleanup in front of FSM_Post. */
    if (c->body&&c->body->terrain_collision.z<0.0f&&c->body->speed.z<0.0f)
        c->body->speed.z=0.0f;
    return MSC(VALIDATE_GRAB)&&MSC(AUTHORED_STEP_HOP)&&MSC(CLEAR_THROW_INSTIGATOR_UNLESS_THROWN)&&
           MSC(COMPONENTS_POST)&&MSC(SHADOW_POST);
}
#undef MSC
