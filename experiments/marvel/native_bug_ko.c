#include "native_bug_ko.h"
#include <math.h>

/* Executable branch constants, not inferred clip or fixture durations. */
static const float knockdown_watchdog=5.0f;
static const float cleanup_gravity_multiplier=1.2f;
static const float h_bounce_sound_speed=100.0f;

static bool impulse_ok(MarvelNativeBugImpulse x) {return isfinite(x.speed)&&isfinite(x.deceleration);}
static int signf(float f) { return (f>0.0f)-(f<0.0f); }
static void send(MarvelNativeBugKO *k,MarvelNativeBugEvent e,int v,float s)
{
    k->svc.event(k->svc.ctx,e,v,s);
}
static void event(MarvelNativeBugKO *k,MarvelNativeBugEvent e) {send(k,e,0,0.0f);}
static void play(MarvelNativeBugKO *k,MarvelNativeBugClip clip) {send(k,MARVEL_NATIVE_KO_ANIM,clip,0.0f);}
static void clear_wave(MarvelNativeBugKO *k)
{
    k->active_in_wave=false;
    send(k,MARVEL_NATIVE_KO_CAMERA_WAVE_FLAG,0,0.0f);
}
bool marvel_native_bug_ko_counts_for_wave(const MarvelNativeBugKO *k,bool active,bool spawner)
{
    return k && (active || spawner) && (k->active_in_wave || spawner);
}
bool marvel_native_bug_ko_init(MarvelNativeBugKO *k,MarvelNativeBugKOConfig cfg,
                               MarvelNativeBugKOServices svc,bool active_in_wave)
{
    if (!k || !svc.event || !svc.global_draw || !impulse_ok(cfg.launch_x)||!impulse_ok(cfg.launch_z)||
        !impulse_ok(cfg.ground_bounce_x)||!impulse_ok(cfg.ground_bounce_z)||
        !isfinite(cfg.gravity_acceleration)||!isfinite(cfg.gravity_cap)||!isfinite(cfg.impulse_scale)||
        !isfinite(cfg.cleanup_fall_impulse)||!isfinite(cfg.flying_delay_min)||!isfinite(cfg.flying_delay_max)||
        !isfinite(cfg.blink_duration)||!isfinite(cfg.blink_interval)||cfg.blink_interval<=0.0f ||
        cfg.predeath_fx||cfg.death_explosion||cfg.grants_kd_invulnerability)
        return false;
    *k=(MarvelNativeBugKO){.cfg=cfg,.svc=svc,.state=MARVEL_NATIVE_BUG_LIVE,
                          .active_in_wave=active_in_wave};
    return true;
}

static bool exit_knockdown(MarvelNativeBugKO *k,MarvelSoloBody *b)
{
    if (k->dead) {
        event(k,MARVEL_NATIVE_KO_END_PREDEATH);
        clear_wave(k);
    }
    /* StopKnockdownHit restores saved bit before the next state enters. */
    b->mask&=~(unsigned)MARVEL_BODY_CAMERA;
    if (k->saved_camera_valid && k->saved_camera) b->mask|=MARVEL_BODY_CAMERA;
    k->saved_camera_valid=false;
    const double draw=k->svc.global_draw(k->svc.ctx);
    if (!(draw>=0.0 && draw<1.0)) return false;
    const float a=k->cfg.flying_delay_min, z=k->cfg.flying_delay_max;
    const float lo=fminf(a,z),hi=fmaxf(a,z);
    k->flying_recover_delay=(float)draw*(hi-lo)+lo;
    return true;
}

static bool enter_down(MarvelNativeBugKO *k,MarvelSoloBody *b)
{
    if (k->state==MARVEL_NATIVE_BUG_KNOCKDOWN && !exit_knockdown(k,b)) return false;
    k->state=MARVEL_NATIVE_BUG_DOWN;
    event(k,MARVEL_NATIVE_KO_DEFER_RING_RELEASE);
    event(k,MARVEL_NATIVE_KO_KO_MESSAGE);
    k->dead=true;
    event(k,MARVEL_NATIVE_KO_DIE);
    clear_wave(k);
    event(k,MARVEL_NATIVE_KO_START_DEATH); /* Enemy.StartDeath reapplies same field false. */
    clear_wave(k);
    event(k,MARVEL_NATIVE_KO_DEATH_FX);
    event(k,MARVEL_NATIVE_KO_DROP_PICKUP);
    b->mask&=~(unsigned)MARVEL_BODY_CAMERA;
    b->acceleration.x=b->acceleration.y=0.0f;
    b->speed=(MarvelRingPoint){0.0f,0.0f,fminf(b->speed.z,0.0f)};
    b->max_speed=(MarvelRingPoint){0.0f,0.0f,fminf(b->max_speed.z,0.0f)};
    b->has_decel_override=false;
    event(k,MARVEL_NATIVE_KO_CLEAR_OVERRIDE_DECEL);
    event(k,MARVEL_NATIVE_KO_RESET_MOTION_FACTOR);
    b->camera_bottom=false;
    play(k,MARVEL_NATIVE_KO_DOWN);
    k->timer=0.0f;k->started_blink=false;
    return true;
}

bool marvel_native_bug_ko_hit(MarvelNativeBugKO *k,MarvelSoloBody *b,MarvelNativeBugKOHit hit)
{
    if (!k || !b || k->state!=MARVEL_NATIVE_BUG_LIVE || !hit.accepted || !hit.authority ||
        !hit.is_fresh_ordinary_damage || !hit.victim_just_died || hit.result_kind!=2u ||
        !hit.hp_before || hit.hp_after || !hit.damage_done ||
        !isfinite(hit.normal_x)||!isfinite(hit.normal_y)||
        !isfinite(hit.freeze_seconds)||!isfinite(hit.damage_bounce_factor)||
        (hit.has_bounce_override_x&&!impulse_ok(hit.override_bounce_x))||
        (hit.has_bounce_override_z&&!impulse_ok(hit.override_bounce_z)))
        return false;
    k->dead=true;
    k->hit=hit;
    event(k,MARVEL_NATIVE_KO_INTERRUPT_OFFENSE);
    if (!k->cfg.on_ko_knockdown) return enter_down(k,b);
    k->state=MARVEL_NATIVE_BUG_KNOCKDOWN;
    event(k,MARVEL_NATIVE_KO_DEFER_RING_RELEASE);
    event(k,MARVEL_NATIVE_KO_CLEAR_FLYING);
    send(k,MARVEL_NATIVE_KO_FREEZE,0,hit.freeze_seconds);
    k->saved_camera=(b->mask&MARVEL_BODY_CAMERA)!=0;
    k->saved_camera_valid=true;
    play(k,MARVEL_NATIVE_KO_ASCEND);
    event(k,MARVEL_NATIVE_KO_BEGIN_PREDEATH);
    k->waiting_collision=true;k->reaction_started=false;k->bounced=false;
    b->camera_bottom=false;
    k->timer=knockdown_watchdog;
    return true;
}

bool marvel_native_bug_ko_cleanup_fall(MarvelNativeBugKO *k,MarvelSoloBody *b)
{
    if (!k || !b || k->state!=MARVEL_NATIVE_BUG_LIVE) return false;
    k->state=MARVEL_NATIVE_BUG_CLEANUP_FALL;
    b->acceleration=(MarvelRingPoint){0.0f,0.0f,k->cfg.gravity_acceleration};
    b->speed=(MarvelRingPoint){0.0f,0.0f,k->cfg.cleanup_fall_impulse};
    b->max_speed=(MarvelRingPoint){0.0f,0.0f,k->cfg.gravity_cap*cleanup_gravity_multiplier};
    event(k,MARVEL_NATIVE_KO_CLEAR_FLYING);
    play(k,MARVEL_NATIVE_KO_ASCEND);
    return true;
}

static void launch(MarvelNativeBugKO *k,MarvelSoloBody *b,MarvelNativeBugKOFrame f)
{
    const MarvelNativeBugKOConfig *c=&k->cfg;
    const float fx=k->hit.has_direction?k->hit.normal_x:(float)-f.horizontal_value;
    const float fy=k->hit.has_direction?k->hit.normal_y:0.0f;
    b->speed=(MarvelRingPoint){(c->launch_x.speed*fx)*c->impulse_scale,
                              (c->launch_x.speed*fy)*c->impulse_scale,
                              c->launch_z.speed*c->impulse_scale};
    b->max_speed=(MarvelRingPoint){c->launch_x.deceleration==0.0f?b->speed.x*c->impulse_scale:0.0f,
                                  c->launch_x.deceleration==0.0f?b->speed.y*c->impulse_scale:0.0f,
                                  c->gravity_cap};
    b->acceleration=(MarvelRingPoint){c->launch_x.deceleration*fabsf(fx),
                                     c->launch_x.deceleration*fabsf(fy),c->gravity_acceleration};
    k->mirror_pending=f.instigator_can_mirror_pushback;
    k->mirror_wait=true;
    if (f.visible_on_screen && c->can_camera_collide) b->mask|=MARVEL_BODY_CAMERA;
    k->reaction_started=true;
}

static void ground_bounce(MarvelNativeBugKO *k,MarvelSoloBody *b)
{
    const MarvelNativeBugKOConfig *c=&k->cfg;
    const bool authored_damage_override=!k->finished_large_bounce;
    const float factor=authored_damage_override?k->hit.damage_bounce_factor:1.0f;
    const MarvelNativeBugImpulse x=authored_damage_override&&k->hit.has_bounce_override_x?
        k->hit.override_bounce_x:c->ground_bounce_x;
    const MarvelNativeBugImpulse z=authored_damage_override&&k->hit.has_bounce_override_z?
        k->hit.override_bounce_z:c->ground_bounce_z;
    b->speed=(MarvelRingPoint){((x.speed*(float)signf(b->speed.x))*factor)*c->impulse_scale,
                              0.0f,(z.speed*factor)*c->impulse_scale};
    b->max_speed=(MarvelRingPoint){0.0f,0.0f,c->gravity_cap};
    b->acceleration=(MarvelRingPoint){x.deceleration,0.0f,c->gravity_acceleration};
    k->bounced=true;
    event(k,MARVEL_NATIVE_KO_AUDIO_BOUNCE);
    k->waiting_collision=true;
}

bool marvel_native_bug_ko_tick(MarvelNativeBugKO *k,MarvelSoloBody *b,float dt,MarvelNativeBugKOFrame f)
{
    if (!k || !b || !isfinite(dt) || dt<0.0f) return false;
    if (k->state==MARVEL_NATIVE_BUG_DOWN) {
        if (!k->cfg.despawn_on_death || (!k->started_blink && !f.clip_finished)) return true;
        if (!k->started_blink) {
            event(k,MARVEL_NATIVE_KO_STOP_ANIM);
            k->started_blink=true;
        }
        const double i=(double)k->cfg.blink_interval;
        send(k,MARVEL_NATIVE_KO_VISIBLE,fmod((double)k->timer,2.0*i)<i,0.0f);
        k->timer+=dt;
        if (k->timer>k->cfg.blink_duration) {
            send(k,MARVEL_NATIVE_KO_VISIBLE,0,0.0f);
            if (!f.death_fx_active) {
                event(k,MARVEL_NATIVE_KO_STOP_BODY_ATTACK);
                event(k,MARVEL_NATIVE_KO_DISABLE_DAMAGE);
                event(k,MARVEL_NATIVE_KO_DESPAWN);
                k->state=MARVEL_NATIVE_BUG_INACTIVE;
            }
        }
        return true;
    }
    if (k->state!=MARVEL_NATIVE_BUG_KNOCKDOWN) return true;
    if (!k->reaction_started) {
        if (f.frozen || f.reaction_paused) return true;
        if (f.horizontal_value!=1 && f.horizontal_value!=-1) return false;
        launch(k,b,f);
    }
    if (k->waiting_collision) { k->waiting_collision=false; return true; }
    const bool on_ground=marvel_body_is_on_ground(b);
    const bool cap_floor=!f.reaction_paused && !on_ground && b->max_speed.z==0.0f && b->floor_height==b->p.z;
    if ((on_ground || cap_floor) && !f.frozen) {
        if (f.active_burn) return false; /* not the confirmed ordinary no-status route */
        if (k->cfg.can_bounce && !k->bounced) {
            ground_bounce(k,b);
            if (f.clip!=MARVEL_NATIVE_KO_BOUNCE) play(k,MARVEL_NATIVE_KO_BOUNCE);
        } else {
            return enter_down(k,b);
        }
    } else if (!k->finished_large_bounce && !on_ground && k->bounced &&
               b->speed.z<=0.0f && k->hit.damage_bounce_factor>1.0f) {
        k->bounced=false;
        k->finished_large_bounce=true;
        if (f.clip!=MARVEL_NATIVE_KO_DESCEND) play(k,MARVEL_NATIVE_KO_DESCEND);
    } else if (b->speed.z<=0.0f && f.clip==MARVEL_NATIVE_KO_ASCEND) {
        play(k,MARVEL_NATIVE_KO_DESCEND);
    }

    k->timer-=dt;
    if (k->timer<=0.0f) {
        event(k,MARVEL_NATIVE_KO_WATCHDOG_DESPAWN);
        event(k,MARVEL_NATIVE_KO_DESPAWN);
        k->state=MARVEL_NATIVE_BUG_INACTIVE; /* distinct from a witnessed exit to KO */
    }
    return true;
}

bool marvel_native_bug_ko_post_tick(MarvelNativeBugKO *k,MarvelSoloBody *b)
{
    if (!k || !b) return false;
    if (k->state==MARVEL_NATIVE_BUG_CLEANUP_FALL) {
        if (b->speed.z<0.0f && marvel_body_has_collided_on_z(b)) return enter_down(k,b);
        return true;
    }
    if (k->state!=MARVEL_NATIVE_BUG_KNOCKDOWN || !k->reaction_started) return true;
    const float x=b->camera_collision.x!=0.0f?b->camera_collision.x:b->terrain_collision.x;
    /* Executable quirk: the nonzero CameraCollision.Y arm reads X. */
    const float y=b->camera_collision.y!=0.0f?b->camera_collision.x:b->terrain_collision.y;
    if (x!=0.0f && b->max_speed.x!=0.0f && signf(b->max_speed.x)==-signf(x)) {
        b->speed.x=-b->speed.x;
        b->max_speed.x=-b->max_speed.x;
        if (fabsf(b->speed.x)>h_bounce_sound_speed) event(k,MARVEL_NATIVE_KO_AUDIO_BOUNCE);
    } else if (y!=0.0f && b->max_speed.y!=0.0f && signf(b->max_speed.y)==-signf(y)) {
        b->speed.y=-b->speed.y;
        b->max_speed.y=-b->max_speed.y;
    }
    if (k->mirror_pending) {
        if (k->mirror_wait) k->mirror_wait=false;
        else {
            if (b->terrain_collision.x!=0.0f) event(k,MARVEL_NATIVE_KO_CHECK_MIRROR_PUSHBACK);
            k->mirror_pending=false;
        }
    }
    return true;
}
