#include "player_idle_inputs.h"
#include <math.h>

bool marvel_player_idle_inputs_dispatch(const MarvelIdleInputsOps *ops,void *ctx,
                                         float dt,bool movement_flag)
{
    if (!ops || !ops->try_action || !ops->enter_state ||
        !ops->dispatch_dodge_or_block || !ops->dispatch_light ||
        !ops->fsm_has_changed || !ops->select_movement ||
        !isfinite(dt) || dt<0.0f)
        return false;
    if (ops->try_action(ctx,MARVEL_IDLE_SWAP)) return true;
    if (ops->try_action(ctx,MARVEL_IDLE_DODGE_BLOCK))
        return ops->dispatch_dodge_or_block(ctx);
    if (ops->try_action(ctx,MARVEL_IDLE_RISE)) return ops->enter_state(ctx,13);
    if (ops->try_action(ctx,MARVEL_IDLE_LAUNCH)) return ops->enter_state(ctx,14);
    if (ops->try_action(ctx,MARVEL_IDLE_FALL)) return ops->enter_state(ctx,9);
    if (ops->try_action(ctx,MARVEL_IDLE_JUMP)) return ops->enter_state(ctx,8);
    if (ops->try_action(ctx,MARVEL_IDLE_LIGHT)) {
        const MarvelIdleLightReply r=ops->dispatch_light(ctx);
        if (r==MARVEL_IDLE_LIGHT_STARTED) return ops->enter_state(ctx,11);
        if (r==MARVEL_IDLE_LIGHT_DECLINED) return ops->select_movement(ctx,dt,movement_flag);
        return false;
    }
    if (ops->try_action(ctx,MARVEL_IDLE_POWER)) return true;
    if (ops->try_action(ctx,MARVEL_IDLE_SPECIAL)) return true;
    if (ops->try_action(ctx,MARVEL_IDLE_CHECK_HEAVY)) return true;
    if (ops->try_action(ctx,MARVEL_IDLE_SHOULD_HEAVY) && ops->fsm_has_changed(ctx))
        return true;
    return ops->select_movement(ctx,dt,movement_flag);
}
