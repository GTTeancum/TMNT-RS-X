#include "stock_hit_freeze.h"
#include <math.h>

static bool ready(const MarvelStockFreezable *s,const MarvelStockFreezableOps *o)
{
    return s&&o&&o->freeze_on_allowed_frames&&o->current_frame_allows_freeze&&
           o->set_animator_paused&&o->can_replicate&&(!o->has_body||o->set_body_displacement_enabled);
}

bool marvel_stock_freeze_start(MarvelStockFreezable *s,const MarvelStockFreezableOps *o,
                              float seconds,bool force,int cheat_level,bool *native_started)
{
    if (!ready(s,o)||!isfinite(seconds)||!native_started) return false;
    s->just_started=true;
    if (cheat_level==1) seconds*=2.0f;
    else if (cheat_level==2) seconds*=3.0f;
    else if (cheat_level==3) seconds*=5.0f;
    else if (cheat_level==4) seconds*=10.0f;
    *native_started=false;
    if (s->ignore_timer>0.0f&&!force) return true;
    s->timer=seconds;
    s->ignore_timer=seconds*2.0f;
    if (o->freeze_on_allowed_frames(o->ctx)&&!o->current_frame_allows_freeze(o->ctx))
        s->waiting_for_frame=true;
    else
        o->set_animator_paused(o->ctx,true);
    /* The body stops even when the animation must wait for an allowed frame. */
    if (o->has_body) o->set_body_displacement_enabled(o->ctx,false);
    *native_started=true;
    return true;
}

bool marvel_stock_freeze_stop(MarvelStockFreezable *s,const MarvelStockFreezableOps *o)
{
    if (!ready(s,o)) return false;
    s->timer=0.0f;
    s->waiting_for_frame=false;
    o->set_animator_paused(o->ctx,false);
    if (o->has_body) o->set_body_displacement_enabled(o->ctx,true);
    s->wants_replication=o->can_replicate(o->ctx);
    return true;
}

bool marvel_stock_freeze_reset(MarvelStockFreezable *s,const MarvelStockFreezableOps *o)
{
    if (!marvel_stock_freeze_stop(s,o)) return false;
    s->ignore_timer=0.0f;
    s->just_started=false;
    return true;
}

bool marvel_stock_freeze_tick(MarvelStockFreezable *s,const MarvelStockFreezableOps *o,float dt)
{
    if (!ready(s,o)||!isfinite(dt)||dt<0.0f) return false;
    s->just_started=false;
    if (s->timer>0.0f) {
        s->timer-=dt;
        if (s->timer<=0.0f) marvel_stock_freeze_stop(s,o);
    }
    if (s->ignore_timer>0.0f) s->ignore_timer-=dt;
    if (s->waiting_for_frame &&
        (o->current_frame_allows_freeze(o->ctx)||!o->freeze_on_allowed_frames(o->ctx))) {
        o->set_animator_paused(o->ctx,true);
        s->waiting_for_frame=false;
    }
    return true;
}

static bool start_actor(MarvelStockFreezeActor *actor,float seconds,bool force,int cheat,bool *started)
{
    return marvel_stock_freeze_start(actor->clock,actor->ops,seconds,force,cheat,started);
}

bool marvel_stock_apply_hit_freeze(MarvelStockFreezeActor *v,MarvelStockFreezeActor *i,
                                   float seconds,unsigned kind,bool has_parry,float parry,int cheat)
{
    if (!v||!v->is_character) return false;
    if (kind==5u&&has_parry) seconds=parry;
    if (!isfinite(seconds)) return false;
    if (!(seconds>0.0f)) return true;
    bool started=false;
    if (v->can_be_frozen) {
        if (!start_actor(v,seconds,false,cheat,&started)) return false;
        if (started&&v->synced_reaction_target&&
            !start_actor(v->synced_reaction_target,seconds,true,cheat,&started)) return false;
    }
    if (i&&(!i->is_character||i->can_be_frozen)) {
        if (!start_actor(i,seconds,false,cheat,&started)) return false;
        if (started&&i->is_character&&i->synchronized_attack_victim&&i->synced_thrown_instigator&&
            !start_actor(i->synced_thrown_instigator,seconds,true,cheat,&started)) return false;
    }
    return true;
}
