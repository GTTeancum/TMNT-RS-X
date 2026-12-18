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
    bool taken;
    if (!ops->try_action(ctx,MARVEL_IDLE_SWAP,&taken)) return false;
    if (taken) return true;
    if (!ops->try_action(ctx,MARVEL_IDLE_DODGE_BLOCK,&taken)) return false;
    if (taken) return ops->dispatch_dodge_or_block(ctx);
    if (!ops->try_action(ctx,MARVEL_IDLE_RISE,&taken)) return false;
    if (taken) return ops->enter_state(ctx,13);
    if (!ops->try_action(ctx,MARVEL_IDLE_LAUNCH,&taken)) return false;
    if (taken) return ops->enter_state(ctx,14);
    if (!ops->try_action(ctx,MARVEL_IDLE_FALL,&taken)) return false;
    if (taken) return ops->enter_state(ctx,9);
    if (!ops->try_action(ctx,MARVEL_IDLE_JUMP,&taken)) return false;
    if (taken) return ops->enter_state(ctx,8);
    if (!ops->try_action(ctx,MARVEL_IDLE_LIGHT,&taken)) return false;
    if (taken) {
        const MarvelIdleLightReply r=ops->dispatch_light(ctx);
        if (r==MARVEL_IDLE_LIGHT_STARTED) return ops->enter_state(ctx,11);
        if (r==MARVEL_IDLE_LIGHT_DECLINED) return ops->select_movement(ctx,dt,movement_flag);
        return false;
    }
    if (!ops->try_action(ctx,MARVEL_IDLE_POWER,&taken)) return false;
    if (taken) return true;
    if (!ops->try_action(ctx,MARVEL_IDLE_SPECIAL,&taken)) return false;
    if (taken) return true;
    if (!ops->try_action(ctx,MARVEL_IDLE_CHECK_HEAVY,&taken)) return false;
    if (taken) return true;
    if (!ops->try_action(ctx,MARVEL_IDLE_SHOULD_HEAVY,&taken)) return false;
    if (taken) {
        bool changed;
        if (!ops->fsm_has_changed(ctx,&changed)) return false;
        if (changed) return true;
    }
    return ops->select_movement(ctx,dt,movement_flag);
}
