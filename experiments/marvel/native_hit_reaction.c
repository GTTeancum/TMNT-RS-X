#include "native_hit_reaction.h"
#include <limits.h>
#include <math.h>

static int sgn(float x) {return (x>0.0f)-(x<0.0f);}
static bool point_ok(MarvelRingPoint x) {return isfinite(x.x)&&isfinite(x.y)&&isfinite(x.z);}
static bool nonzero(MarvelRingPoint x) {return x.x!=0.0f||x.y!=0.0f||x.z!=0.0f;}

bool marvel_hurt_clock_tick(MarvelQuickHits *k,float dt)
{
    if (!k||!isfinite(dt)||dt<0.0f) return false;
    if (k->remaining>0.0f) k->remaining-=dt;
    if (k->post_recovery_ignore>0.0f) k->post_recovery_ignore-=dt;
    return true;
}

bool marvel_hurt_register_positive(MarvelQuickHits *k,float effective)
{
    if (!k||!isfinite(effective)||!isfinite(k->window)) return false;
    if (effective>0.0f) {
        if (k->remaining<=0.0f) {k->count=0;k->remaining=k->window;}
        if (k->count==INT_MAX) return false;
        ++k->count;
    }
    return true;
}

bool marvel_hurt_classify(const MarvelQuickHits *k,MarvelOrdinaryHitData d,int hp,
                          const MarvelStockHurtHealthOutcome *health,MarvelOrdinaryHitResult *out)
{
    if (!k||!out||!health||!d.admitted||!d.authority||d.has_unhandled_damage_rules||
        !isfinite(d.effective)||!isfinite(d.freeze_seconds)||!isfinite(d.hurt_seconds)||
        !isfinite(d.shove_speed)||!isfinite(d.shove_decel)||!point_ok(d.normal)) return false;
    *out=(MarvelOrdinaryHitResult){.kind=MARVEL_HIT_NONE,.data=d,.hp_before=health->old_hp,
        .hp_after=hp,.damage_done=health->hp_lost,.damage_accepted=health->accepted};
    if (!health->accepted) return true; /* no InternalProcessAttackResult path */
    out->was_on_ground=d.grounded;
    out->victim_just_died=d.can_die && health->alive_before && health->dead_after;
    if (!health->dead_after && health->reinforcement_is_now_zero) {
        out->kind=MARVEL_HIT_REINFORCED_BREAK;
        return true;
    }
    if (!health->dead_after && d.currently_armored) {
        out->kind=MARVEL_HIT_ARMOR;
        return true;
    }
    const bool normal_threshold=d.can_knockdown&&d.can_ko_damage&&k->post_recovery_ignore<=0.0f&&
        (d.damage_info_knockdown||(d.knockdown_threshold>=0&&k->count>=d.knockdown_threshold&&k->remaining>=0.0f));
    if (d.damage_type_does_knockdown||health->dead_after||normal_threshold) {
        out->kind=MARVEL_HIT_KNOCKDOWN;
        out->used_player_fallback_kd=!d.damage_type_does_knockdown&&!health->dead_after&&normal_threshold;
    } else if (!d.currently_ko_state) out->kind=MARVEL_HIT_NORMAL;
    return true;
}

MarvelHitRoute marvel_hurt_route(MarvelHitActorKind actor,const MarvelOrdinaryHitResult *r,
                                 bool grounded,bool in_knockdown,float ignore,bool bug_kd_on_ko)
{
    if (!r || !r->damage_accepted) return MARVEL_HIT_STAY;
    if (actor==MARVEL_HIT_PLAYER) {
        if (r->kind==MARVEL_HIT_KNOCKDOWN) return MARVEL_PLAYER_ROUTE_KNOCKDOWN;
        if (r->kind!=MARVEL_HIT_NORMAL || !(r->data.reaction_bits&1u)) return MARVEL_HIT_STAY;
        return grounded?MARVEL_PLAYER_ROUTE_HURT:MARVEL_PLAYER_ROUTE_KNOCKDOWN;
    }
    if (r->kind==MARVEL_HIT_KNOCKDOWN)
        return r->hp_after<=0 && !bug_kd_on_ko?MARVEL_BUG_ROUTE_KO:MARVEL_BUG_ROUTE_KNOCKDOWN;
    if (r->kind!=MARVEL_HIT_NORMAL) return MARVEL_HIT_STAY;
    if ((!grounded && ignore<=0.0f)||in_knockdown) return MARVEL_BUG_ROUTE_KNOCKDOWN;
    return MARVEL_BUG_ROUTE_HURT;
}

static bool call(MarvelHurtEventApi api,MarvelHurtEvent e,int arg,float dt)
{
    return api.call(api.ctx,e,arg,dt);
}
static void init_push(MarvelHitPushback *p,MarvelRingPoint d,float speed,float decel)
{
    p->dir=d;p->speed=speed;p->deceleration=decel;p->check_mirror=false;p->wait_mirror=false;
}
static void set_decel(MarvelSoloBody *b,float v)
{
    b->has_decel_override=true;b->override_deceleration=(MarvelRingPoint){v,v,v};
}
static float sum_clamp(float v,float add) { return fminf(fmaxf(v+add,fminf(v,add)),fmaxf(v,add)); }
static void apply_push(MarvelHitPushback *p,MarvelSoloBody *b,MarvelHitPushback *inst,MarvelSoloBody *other)
{
    if (!p->can_push || !nonzero(p->dir)) return;
    b->speed.x=sum_clamp(b->speed.x,(p->dir.x*p->speed)*p->speed_factor);
    b->speed.y=sum_clamp(b->speed.y,(p->dir.y*p->speed)*p->speed_factor);
    b->speed.z=sum_clamp(b->speed.z,(p->dir.z*p->speed)*p->speed_factor);
    set_decel(b,p->deceleration);p->decel_remaining=.15f;
    p->instigator=NULL;p->instigator_body=NULL;
    if (inst && other) {
        p->initial_speed=b->speed;p->last_position=b->p;
        p->instigator=inst;p->instigator_body=other;
        p->check_mirror=inst->can_be_mirrored;p->wait_mirror=true;
    }
}

bool marvel_hurt_pushback_tick(MarvelHitPushback *p,MarvelSoloBody *b,float dt)
{
    if (!p||!b||!isfinite(dt)||dt<0.0f) return false;
    const float old=p->decel_remaining;
    p->decel_remaining-=dt;
    if (old>0.0f && p->decel_remaining<=0.0f) b->has_decel_override=false;
    if (!p->check_mirror || !p->instigator || !p->instigator_body || !p->can_push) return true;
    if (p->wait_mirror) {p->wait_mirror=false; return true;}
    const MarvelRingPoint d=p->dir,t=b->terrain_collision,c=b->camera_collision;
    const bool mirror=(d.x!=0.0f&&t.x!=0.0f&&sgn(d.x)!=sgn(t.x)) ||
        (d.y!=0.0f&&t.y!=0.0f&&sgn(d.y)!=sgn(t.y)) ||
        (d.x!=0.0f&&c.y!=0.0f&&sgn(d.x)!=sgn(c.x)) ||
        (b->has_scene&&d.z!=0.0f&&t.z!=0.0f&&sgn(d.z)!=sgn(t.z));
    if (mirror) {
        b->speed.x=0.0f;
        b->has_decel_override=false;
        MarvelHitPushback *inst=p->instigator;
        MarvelSoloBody *other=p->instigator_body;
        init_push(inst,(MarvelRingPoint){-d.x,-d.y,-d.z},p->speed,p->deceleration);
        inst->mirrored=true;
        other->speed.x=-p->initial_speed.x;
        set_decel(other,inst->deceleration);inst->decel_remaining=.15f;
    }
    p->check_mirror=false;
    return true;
}

bool marvel_hurt_enter(MarvelOrdinaryHurt *s,MarvelSoloBody *b,float *timer,
                       const MarvelOrdinaryHitResult *r,MarvelHurtFrame f,MarvelHurtEventApi api)
{
    if (!s||!b||!timer||!r||!api.call||!r->damage_accepted||r->kind!=MARVEL_HIT_NORMAL||
        !isfinite(f.gravity_accel)||!isfinite(f.gravity_cap)||!isfinite(f.hurt_factor)) return false;
    b->speed=(MarvelRingPoint){0};b->max_speed=(MarvelRingPoint){0.0f,0.0f,f.gravity_cap};
    if (s->actor==MARVEL_HIT_PLAYER) b->acceleration=(MarvelRingPoint){0.0f,0.0f,f.gravity_accel};
    else (void)call(api,MARVEL_HURT_PLAY_HITSTUN,0,0.0f);
    s->current=*r;s->present=true;s->reaction_started=false;
    bool victim_frozen=f.frozen;
    if (r->data.freeze_seconds>0.0f) {
        if (f.can_freeze_victim) victim_frozen=call(api,MARVEL_HURT_FREEZE_VICTIM,0,r->data.freeze_seconds);
        if (f.instigator_exists&&f.can_freeze_instigator)
            (void)call(api,MARVEL_HURT_FREEZE_INSTIGATOR,0,r->data.freeze_seconds);
    }
    init_push(&s->push,r->data.normal,r->data.shove_speed,r->data.shove_decel);
    const float hurt=r->data.hurt_seconds*f.hurt_factor;
    (void)call(api,MARVEL_HURT_CAMERA_SHAKE,0,0.0f);
    if (!s->saved_camera_valid) {
        s->saved_camera=(b->mask&MARVEL_BODY_CAMERA)!=0;
        s->saved_camera_valid=true;
    }
    if (s->actor==MARVEL_HIT_BUG) {
        if (f.face_instigator) (void)call(api,MARVEL_HURT_FACE_INSTIGATOR,0,0.0f);
        *timer=hurt;
    } else {
        (void)call(api,MARVEL_HURT_CLEAR_PLAYER_BUFFER,4,0.0f);
        if (f.previous_fsm_state==31) {
            (void)call(api,MARVEL_HURT_FACE_INSTIGATOR,0,0.0f);
            return true;
        }
        if (!f.instigator_exists) return true;
        if (f.instigator_enemy_instigator) (void)call(api,MARVEL_HURT_SET_SWAP_TARGET,0,0.0f);
        *timer=hurt;
        (void)call(api,MARVEL_HURT_PLAY_HITSTUN,0,0.0f);
        if (victim_frozen) (void)call(api,MARVEL_HURT_PAUSE_PLAYER_ART,0,0.0f);
    }
    return true;
}

bool marvel_hurt_tick(MarvelOrdinaryHurt *s,MarvelSoloBody *b,float *timer,float dt,
                      MarvelHurtFrame f,MarvelOrdinaryHurt *inst,MarvelSoloBody *other,MarvelHurtEventApi api)
{
    if (!s||!b||!timer||!api.call||!s->present||!isfinite(dt)||dt<0.0f) return false;
    if (!s->reaction_started && !f.frozen) {
        const bool is_ko=s->current.hp_after<=0;
        const bool could_push=s->push.can_push;
        if (f.apply_pushback_on_ko) s->push.can_push=true;
        if (!is_ko||f.apply_pushback_on_ko)
            apply_push(&s->push,b,inst?&inst->push:NULL,other);
        s->push.can_push=could_push;
        if (!is_ko&&f.can_shake_on_hurt) (void)call(api,MARVEL_HURT_START_SHAKE,0,0.0f);
        if (f.visible_on_screen&&f.can_camera_collide) b->mask|=MARVEL_BODY_CAMERA;
        s->reaction_started=true;
    }
    if (s->actor==MARVEL_HIT_PLAYER) {
        (void)call(api,MARVEL_HURT_PLAYER_SPRINT_START,0,0.0f);
        (void)call(api,MARVEL_HURT_PLAYER_SPRINT_UPDATE,f.player_direction_present,dt);
    }
    if (f.frozen) return true;
    *timer-=dt;
    if (s->actor==MARVEL_HIT_BUG) {
        if (*timer>0.0f) return true;
        if (f.local_authority&&f.enemy_grudge_on_end&&f.enemy_grudge_available) {
            (void)call(api,MARVEL_HURT_ENEMY_GRUDGE,0,0.0f);
            return true;
        }
        int state=7;
        if (f.enemy_hurt_return_state!=7) state=f.enemy_hurt_return_state;
        else if (f.has_target&&f.local_authority)
            state=!f.has_ring_slot?5:(f.has_seek_destination&&f.seek_dist_sq<36.0f?7:8);
        (void)call(api,MARVEL_HURT_ENEMY_CHANGE_STATE,state,0.0f);
    } else if (*timer<=0.0f) {
        if (!call(api,MARVEL_HURT_PLAYER_CHECK_SPRINT,f.player_direction_present,0.0f))
            (void)call(api,MARVEL_HURT_PLAYER_RESUME_MOVEMENT,1,dt);
    } else if (!call(api,MARVEL_HURT_PLAYER_CHECK_POWER,0,0.0f)&&
               !call(api,MARVEL_HURT_PLAYER_CHECK_SPECIAL,0,0.0f)&&f.player_swap_target_exists) {
        (void)call(api,MARVEL_HURT_PLAYER_CHECK_SWAP,0,0.0f);
    }
    return true;
}

void marvel_hurt_exit(MarvelOrdinaryHurt *s,MarvelSoloBody *b)
{
    if (!s||!b) return;
    s->present=false;
    b->mask&=~(unsigned)MARVEL_BODY_CAMERA;
    if (s->saved_camera_valid&&s->saved_camera) b->mask|=MARVEL_BODY_CAMERA;
    s->saved_camera_valid=false;
}
