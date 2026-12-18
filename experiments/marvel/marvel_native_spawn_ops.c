#include "marvel_native_spawn_ops.h"

#include <math.h>
#include <string.h>

static bool valid_text(MarvelCookedBytes b)
{
    return !b.size||(b.data&&!memchr(b.data,0,b.size));
}

MarvelNativeSpawnStatus marvel_native_spawn_translate(const MarvelCookedSpawnAction *a,MarvelNativeSpawnOp *out)
{
    if(!a||!out) return MARVEL_NATIVE_SPAWN_BAD_INPUT;
    bool waits=false;
    switch(a->kind) {
    case MARVEL_COOKED_SPAWN_TRIGGER:
        *out=(MarvelNativeSpawnOp){.decoded=*a};
        return MARVEL_NATIVE_SPAWN_MARKER; /* never executes SpawnTrigger.Start */
    case MARVEL_COOKED_SPAWN_PLAY_ANIMATION:
        if(!valid_text(a->u.text)||!a->u.text.size) return MARVEL_NATIVE_SPAWN_UNSUPPORTED;
        break;
    case MARVEL_COOKED_SPAWN_WAIT_TIME:
        if(!isfinite(a->u.number)) return MARVEL_NATIVE_SPAWN_BAD_INPUT;
        waits=true;
        break;
    case MARVEL_COOKED_SPAWN_DROP:
        waits=true;
        break;
    case MARVEL_COOKED_SPAWN_JUMP:
        if(!isfinite(a->u.jump.vertical)||!isfinite(a->u.jump.horizontal)||!isfinite(a->u.jump.speed))
            return MARVEL_NATIVE_SPAWN_BAD_INPUT;
        waits=true;
        break;
    case MARVEL_COOKED_SPAWN_RUNIN:
        if(!valid_text(a->u.run.animation_override)||!isfinite(a->u.run.gravity_acceleration)||
           !isfinite(a->u.run.gravity_max_speed)||!isfinite(a->u.run.offscreen_distance)||
           !isfinite(a->u.run.distance)) return MARVEL_NATIVE_SPAWN_BAD_INPUT;
        if(a->u.run.is_fly_in||a->u.run.is_landing||a->u.run.is_walk||a->u.run.force_walk_speed)
            return MARVEL_NATIVE_SPAWN_UNSUPPORTED;
        waits=true;
        break;
    case MARVEL_COOKED_SPAWN_ATTACK:
        /* Current-position branch ignores the unused offsets. Align flag
         * would run UpdateTarget, which is not this narrower hook. */
        if(a->u.attack.position_mode!=0||a->u.attack.align_with_target)
            return MARVEL_NATIVE_SPAWN_UNSUPPORTED;
        break;
    default: return MARVEL_NATIVE_SPAWN_UNSUPPORTED;
    }
    *out=(MarvelNativeSpawnOp){.decoded=*a,.may_wait=waits};
    return MARVEL_NATIVE_SPAWN_OK;
}

static MarvelNativeSpawnStatus validate(const MarvelNativeSpawnOp *p,const MarvelNativeSpawnOps *o,
                                       Enemy *e,Scene *s)
{
    if(!p||!o||!e||!s||!o->owns_local_enemy) return MARVEL_NATIVE_SPAWN_BAD_INPUT;
    MarvelNativeSpawnOp checked;
    const MarvelNativeSpawnStatus rc=marvel_native_spawn_translate(&p->decoded,&checked);
    if(rc!=MARVEL_NATIVE_SPAWN_OK) return rc;
    if(p->may_wait!=checked.may_wait) return MARVEL_NATIVE_SPAWN_BAD_INPUT;
    bool owned=false;
    if(!o->owns_local_enemy(o->ctx,e,s,&owned)) return MARVEL_NATIVE_SPAWN_OWNER_ERROR;
    return owned?MARVEL_NATIVE_SPAWN_OK:MARVEL_NATIVE_SPAWN_UNSUPPORTED;
}

static MarvelNativeSpawnStatus effect(bool ok)
{
    return ok?MARVEL_NATIVE_SPAWN_OK:MARVEL_NATIVE_SPAWN_OWNER_ERROR;
}

MarvelNativeSpawnStatus marvel_native_spawn_start(const MarvelNativeSpawnOp *p,const MarvelNativeSpawnOps *o,
                                                  Enemy *e,Scene *s)
{
    const MarvelNativeSpawnStatus rc=validate(p,o,e,s);
    if(rc!=MARVEL_NATIVE_SPAWN_OK) return rc;
    const MarvelCookedSpawnAction *a=&p->decoded;
    switch(a->kind) {
    case MARVEL_COOKED_SPAWN_PLAY_ANIMATION: {
        const char *clip=NULL;
        if(!o->native_clip_name||!o->native_clip_name(o->ctx,e,a->u.text,&clip)||!clip||!*clip)
            return MARVEL_NATIVE_SPAWN_OWNER_ERROR;
        charPlayAnimation(&e->c,clip,false,1.f);
        return MARVEL_NATIVE_SPAWN_OK;
    }
    case MARVEL_COOKED_SPAWN_WAIT_TIME:
        return MARVEL_NATIVE_SPAWN_OK;
    case MARVEL_COOKED_SPAWN_DROP: {
        float h=0.f;
        const Vec3 prior=e->c.obj.pos;
        if(!o->logical_height||!o->publish_position||!o->set_fall_target_z||!o->enter_fall||
           !o->ignore_replicated_position||!o->logical_height(o->ctx,s,&h)||
           !isfinite(h)||h<=0.f||!isfinite(h+20.f)||!isfinite(prior.x)||
           !isfinite(prior.y)||!isfinite(prior.z))
            return MARVEL_NATIVE_SPAWN_OWNER_ERROR;
        return effect(o->set_fall_target_z(o->ctx,e,s,prior.z)&&
                      o->publish_position(o->ctx,e,s,(Vec3){prior.x,prior.y,h+20.f})&&
                      o->enter_fall(o->ctx,e,s)&&o->ignore_replicated_position(o->ctx,e,s,true));
    }
    case MARVEL_COOKED_SPAWN_JUMP:
        return effect(o->enter_jump&&o->ignore_replicated_position&&
                      o->enter_jump(o->ctx,e,s,a->u.jump.vertical,a->u.jump.horizontal,a->u.jump.speed)&&
                      o->ignore_replicated_position(o->ctx,e,s,true));
    case MARVEL_COOKED_SPAWN_RUNIN: {
        const MarvelNativeSpawnRun run={a->u.run.animation_override,a->u.run.gravity_acceleration,
            a->u.run.gravity_max_speed,a->u.run.offscreen_distance,a->u.run.distance};
        return effect(o->enter_ground_run&&o->enter_ground_run(o->ctx,e,s,&run));
    }
    case MARVEL_COOKED_SPAWN_ATTACK:
        return effect(o->publish_position&&o->start_configured_attack&&o->ignore_replicated_position&&
                      o->publish_position(o->ctx,e,s,e->c.obj.pos)&&
                      o->start_configured_attack(o->ctx,e,s)&&o->ignore_replicated_position(o->ctx,e,s,true));
    default: return MARVEL_NATIVE_SPAWN_UNSUPPORTED;
    }
}

MarvelNativeSpawnStatus marvel_native_spawn_done(const MarvelNativeSpawnOp *p,const MarvelNativeSpawnOps *o,
   Enemy *e,Scene *s,float elapsed,bool *done)
{
    if(!done||!isfinite(elapsed)||elapsed<0.f) return MARVEL_NATIVE_SPAWN_BAD_INPUT;
    const MarvelNativeSpawnStatus rc=validate(p,o,e,s);
    if(rc!=MARVEL_NATIVE_SPAWN_OK) return rc;
    bool value=false;
    switch(p->decoded.kind) {
    case MARVEL_COOKED_SPAWN_PLAY_ANIMATION:
    case MARVEL_COOKED_SPAWN_ATTACK:
        value=true; /* base IsDone, or CurrentPosition Attack immediate branch */
        break;
    case MARVEL_COOKED_SPAWN_WAIT_TIME:
        value=elapsed>=p->decoded.u.number;
        break;
    case MARVEL_COOKED_SPAWN_JUMP:
        if(p->decoded.u.jump.end_at_peak) {
            float vz=0.f;
            if(!o->observe_body_vz||!o->observe_body_vz(o->ctx,e,s,&vz)||!isfinite(vz))
                return MARVEL_NATIVE_SPAWN_OWNER_ERROR;
            value=vz<=0.f;
            break;
        }
        /* fall through: true nested jump/fall completion, not floor contact alone */
    case MARVEL_COOKED_SPAWN_DROP:
        if(!o->observe_jump_fall_done||!o->observe_jump_fall_done(o->ctx,e,s,&value))
            return MARVEL_NATIVE_SPAWN_OWNER_ERROR;
        break;
    case MARVEL_COOKED_SPAWN_RUNIN:
        if(!o->observe_run_done||!o->observe_run_done(o->ctx,e,s,&value))
            return MARVEL_NATIVE_SPAWN_OWNER_ERROR;
        break;
    default: return MARVEL_NATIVE_SPAWN_UNSUPPORTED;
    }
    *done=value;
    return MARVEL_NATIVE_SPAWN_OK;
}

MarvelNativeSpawnStatus marvel_native_spawn_stop(const MarvelNativeSpawnOp *p,const MarvelNativeSpawnOps *o,
                                                 Enemy *e,Scene *s)
{
    const MarvelNativeSpawnStatus rc=validate(p,o,e,s);
    if(rc!=MARVEL_NATIVE_SPAWN_OK) return rc;
    switch(p->decoded.kind) {
    case MARVEL_COOKED_SPAWN_PLAY_ANIMATION:
    case MARVEL_COOKED_SPAWN_WAIT_TIME: return MARVEL_NATIVE_SPAWN_OK;
    case MARVEL_COOKED_SPAWN_DROP:
    case MARVEL_COOKED_SPAWN_JUMP:
    case MARVEL_COOKED_SPAWN_ATTACK:
        return effect(o->ignore_replicated_position&&o->ignore_replicated_position(o->ctx,e,s,false));
    case MARVEL_COOKED_SPAWN_RUNIN:
        return effect(o->clear_run_seek&&o->clear_run_seek(o->ctx,e,s));
    default: return MARVEL_NATIVE_SPAWN_UNSUPPORTED;
    }
}
