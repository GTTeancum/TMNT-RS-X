#include "native_player_knockdown.h"
#include <math.h>

static int sign(float f) {return (f>0.0f)-(f<0.0f);}
static bool impulse_ok(MarvelPlayerKDImpulse a) {return isfinite(a.speed)&&isfinite(a.deceleration);}
static bool call(MarvelPlayerKD *p,MarvelPlayerKDEvent e,int arg,float dt)
{
    return p->ops.event(p->ops.ctx,e,arg,dt);
}
static void event(MarvelPlayerKD *p,MarvelPlayerKDEvent e) {(void)call(p,e,0,0.0f);}
static void play(MarvelPlayerKD *p,MarvelPlayerKDClip clip) {(void)call(p,MARVEL_PK_ANIM,clip,0.0f);}

bool marvel_player_kd_init(MarvelPlayerKD *p,MarvelPlayerKDConfig c,MarvelPlayerKDOps ops)
{
    if (!p||!ops.event||!ops.victim_freeze||!ops.victim_freeze->clock||!ops.quick||
        !impulse_ok(c.ground_x)||!impulse_ok(c.ground_z)||!isfinite(c.gravity_accel)||
        !isfinite(c.gravity_cap)||!isfinite(c.impulse_scale)||!isfinite(c.post_recovery_ignore_duration)||
        !isfinite(c.getup_invulnerability)||!isfinite(c.ko_single)||!isfinite(c.ko_multi))
        return false;
    *p=(MarvelPlayerKD){.cfg=c,.ops=ops};
    return true;
}

bool marvel_player_kd_external_exit(MarvelPlayerKD *p,MarvelSoloBody *b,int next,MarvelPlayerKDFrame f)
{
    if (!p||!b) return false;
    if (p->phase==MARVEL_PLAYER_KD_FALL) {
        b->mask&=~(unsigned)MARVEL_BODY_CAMERA;
        if (p->camera_valid&&p->camera_saved) b->mask|=MARVEL_BODY_CAMERA;
        p->camera_valid=false;
        p->ops.quick->post_recovery_ignore=p->cfg.post_recovery_ignore_duration;
        (void)call(p,MARVEL_PK_SET_CAN_HURT,1,0.0f);
    } else if (p->phase==MARVEL_PLAYER_KD_GETUP) {
        (void)call(p,MARVEL_PK_START_GETUP_INVULN,0,p->cfg.getup_invulnerability);
    } else if (p->phase==MARVEL_PLAYER_KD_DEAD) {
        p->death_complete=false;
        if (next!=3 && f.hp==0) (void)call(p,MARVEL_PK_RESTORE_HP,f.max_hp,0.0f);
        (void)call(p,MARVEL_PK_SET_CAN_HURT,1,0.0f);
        b->camera_bottom=true;
        event(p,MARVEL_PK_CLEAR_KO_AT_REST);
    } else if (p->phase==MARVEL_PLAYER_KD_SWAPOUT) {
        event(p,MARVEL_PK_SWAPOUT_UNPAUSE);
    }
    p->phase=MARVEL_PLAYER_KD_NONE;
    return true;
}

bool marvel_player_kd_enter(MarvelPlayerKD *p,MarvelSoloBody *b,const MarvelPlayerKDHit *h,
                            MarvelStockFreezeActor *instigator)
{
    if (!p||!b||!h||p->phase!=MARVEL_PLAYER_KD_NONE||!h->resolved.damage_accepted||
        !h->resolved.data.authority||h->committed_route!=MARVEL_PLAYER_ROUTE_KNOCKDOWN||
        h->requires_unimplemented_vertical_reposition||
        (h->resolved.kind!=MARVEL_HIT_KNOCKDOWN &&
         (h->resolved.kind!=MARVEL_HIT_NORMAL||!(h->resolved.data.reaction_bits&1u)))||
        !impulse_ok(h->launch_x)||!impulse_ok(h->launch_z)||!isfinite(h->bounce_factor)||
        (h->has_bounce_x_override&&!impulse_ok(h->bounce_x_override))||
        (h->has_bounce_z_override&&!impulse_ok(h->bounce_z_override)))
        return false;
    p->hit=*h;p->phase=MARVEL_PLAYER_KD_FALL;
    (void)call(p,MARVEL_PK_STATE_RECEIPT,p->phase,0.0f);
    event(p,MARVEL_PK_CLEAR_FLYING);
    play(p,MARVEL_PLAYER_KD_ASCENDING);
    if (!marvel_stock_apply_hit_freeze(p->ops.victim_freeze,instigator,
        h->resolved.data.freeze_seconds,(unsigned)h->resolved.kind,false,0.0f,0)) return false;
    p->ops.quick->remaining=0.0f;
    event(p,MARVEL_PK_FACE_FROM_DAMAGE);
    if (h->camera_shake_duration>0.0f) event(p,MARVEL_PK_HIT_CAMERA_SHAKE);
    p->started=false;p->bounced=false;p->waiting_collision=true;
    p->camera_saved=(b->mask&MARVEL_BODY_CAMERA)!=0;p->camera_valid=true;
    (void)call(p,MARVEL_PK_SET_CAN_HURT,0,0.0f);
    if (h->resolved.hp_after<=0) b->camera_bottom=false;
    event(p,MARVEL_PK_SOUND_KD);
    return true;
}

static void launch(MarvelPlayerKD *p,MarvelSoloBody *b,MarvelPlayerKDFrame f)
{
    const float x=p->hit.has_direction?p->hit.resolved.data.normal.x:(float)-f.horizontal_value;
    const float y=p->hit.has_direction?p->hit.resolved.data.normal.y:0.0f;
    const MarvelPlayerKDImpulse h=p->hit.launch_x,v=p->hit.launch_z;
    const float scale=p->cfg.impulse_scale;
    b->speed=(MarvelRingPoint){(h.speed*x)*scale,(h.speed*y)*scale,v.speed*scale};
    b->max_speed=(MarvelRingPoint){h.deceleration==0.0f?b->speed.x*scale:0.0f,
                                  h.deceleration==0.0f?b->speed.y*scale:0.0f,p->cfg.gravity_cap};
    b->acceleration=(MarvelRingPoint){h.deceleration*fabsf(x),h.deceleration*fabsf(y),p->cfg.gravity_accel};
    if (f.visible_on_screen&&f.can_camera_collide) b->mask|=MARVEL_BODY_CAMERA;
    p->mirror_pending=f.instigator_can_mirror;p->mirror_wait=true;
    p->started=true;
}

static void bounce(MarvelPlayerKD *p,MarvelSoloBody *b)
{
    /* Player passes true to StartKnockdownBounce each actual first landing;
     * it never takes the Enemy large-rearm branch. */
    const MarvelPlayerKDImpulse x=p->hit.has_bounce_x_override?p->hit.bounce_x_override:p->cfg.ground_x;
    const MarvelPlayerKDImpulse z=p->hit.has_bounce_z_override?p->hit.bounce_z_override:p->cfg.ground_z;
    b->speed=(MarvelRingPoint){((x.speed*(float)sign(b->speed.x))*p->hit.bounce_factor)*p->cfg.impulse_scale,
                              0.0f,(z.speed*p->hit.bounce_factor)*p->cfg.impulse_scale};
    b->max_speed=(MarvelRingPoint){0.0f,0.0f,p->cfg.gravity_cap};
    b->acceleration=(MarvelRingPoint){x.deceleration,0.0f,p->cfg.gravity_accel};
    p->bounced=true;
    event(p,MARVEL_PK_SOUND_BOUNCE);
    play(p,MARVEL_PLAYER_KD_BOUNCE);
}

static void sprint(MarvelPlayerKD *p,MarvelPlayerKDFrame f,float dt)
{
    event(p,MARVEL_PK_SPRINT_START);
    (void)call(p,MARVEL_PK_SPRINT_UPDATE,f.direction_present,dt);
}
static void getup(MarvelPlayerKD *p,MarvelSoloBody *b)
{
    p->phase=MARVEL_PLAYER_KD_GETUP;
    (void)call(p,MARVEL_PK_STATE_RECEIPT,p->phase,0.0f);
    b->speed=(MarvelRingPoint){0};b->acceleration=(MarvelRingPoint){0.0f,0.0f,p->cfg.gravity_accel};
    b->max_speed=(MarvelRingPoint){0.0f,0.0f,p->cfg.gravity_cap};
    play(p,MARVEL_PLAYER_KD_DOWN);
    event(p,MARVEL_PK_SETUP_CHECK_HEAVY);
}
static void ko(MarvelPlayerKD *p,MarvelSoloBody *b,MarvelPlayerKDFrame f)
{
    p->phase=MARVEL_PLAYER_KD_DEAD;
    (void)call(p,MARVEL_PK_STATE_RECEIPT,p->phase,0.0f);
    (void)call(p,MARVEL_PK_SET_CAN_HURT,0,0.0f);
    p->death_complete=false;
    event(p,MARVEL_PK_SOUND_KO_ACTOR);
    event(p,MARVEL_PK_SOUND_KO_INACTIVE);
    event(p,MARVEL_PK_START_DEATH);
    play(p,MARVEL_PLAYER_KD_KO);
    b->max_speed.x=b->max_speed.y=0.0f;
    p->ko_timer=f.registered_other_living_player?p->cfg.ko_multi:p->cfg.ko_single;
    event(p,MARVEL_PK_SOUND_KO_DEFAULT);
    if (f.current_character_info_exists) event(p,MARVEL_PK_SOUND_KO_ACTOR);
    if (f.hp<=0) b->camera_bottom=false;
    (void)call(p,MARVEL_PK_STOP_SPECIAL_HOLD,1,0.0f);
    event(p,MARVEL_PK_CLEAR_KO_AT_REST);
}
bool marvel_player_kd_tick(MarvelPlayerKD *p,MarvelSoloBody *b,float dt,MarvelPlayerKDFrame f)
{
    if (!p||!b||!isfinite(dt)||dt<0.0f) return false;
    if (p->phase==MARVEL_PLAYER_KD_FALL) {
        if (call(p,MARVEL_PK_TRY_HERO_SWAP,0,0.0f)) return true;
        if (!p->started && !f.reaction_paused && !(p->ops.victim_freeze->clock->timer>0.0f)) {
            if (!p->hit.has_direction && f.horizontal_value!=1 && f.horizontal_value!=-1) return false;
            launch(p,b,f);
        }
        sprint(p,f,dt);
        if (!p->started) return true;
        if (p->waiting_collision) {p->waiting_collision=false;return true;}
        if (marvel_body_is_on_ground(b)) {
            if (!p->bounced) {bounce(p,b);return true;}
            if (!f.authority||!f.animator_available||!f.clip_finished) return true;
            const int next=f.hp<=0?MARVEL_PLAYER_KD_DEAD:
                f.is_active_hero_object?MARVEL_PLAYER_KD_GETUP:MARVEL_PLAYER_KD_SWAPOUT;
            if (!marvel_player_kd_external_exit(p,b,next,f)) return false;
            if (next==MARVEL_PLAYER_KD_DEAD) ko(p,b,f);
            else if (next==MARVEL_PLAYER_KD_GETUP) getup(p,b);
            else {
                p->phase=MARVEL_PLAYER_KD_SWAPOUT;
                (void)call(p,MARVEL_PK_STATE_RECEIPT,p->phase,0.0f);
                event(p,MARVEL_PK_SWAPOUT_ENTER);
            }
        } else if (b->speed.z<=0.0f && f.clip==MARVEL_PLAYER_KD_ASCENDING) {
            play(p,MARVEL_PLAYER_KD_DESCENDING);
        }
    } else if (p->phase==MARVEL_PLAYER_KD_GETUP) {
        sprint(p,f,dt);
        if (!f.animator_available||!f.clip_finished) return true;
        if (f.clip==MARVEL_PLAYER_KD_DOWN) {play(p,MARVEL_PLAYER_KD_GETUP_CLIP);return true;}
        if (call(p,MARVEL_PK_TRY_HEAVY,0,dt)) return true;
        if (call(p,MARVEL_PK_TRY_SPRINT,f.direction_present,0.0f)) return true;
        (void)call(p,MARVEL_PK_RESUME_MOVEMENT,1,dt);
    } else if (p->phase==MARVEL_PLAYER_KD_DEAD) {
        if (f.clip_finished&&f.clip==MARVEL_PLAYER_KD_BOUNCE) play(p,MARVEL_PLAYER_KD_KO);
        if (!f.authority) return true;
        if (f.hp>0) {
            if (!marvel_player_kd_external_exit(p,b,5,f)) return false;
            event(p,MARVEL_PK_CHANGE_IDLE);
            return true;
        }
        if (p->ko_timer>0.0f) p->ko_timer-=dt;
        if (p->ko_timer>0.0f||p->death_complete) return true;
        p->death_complete=true;
        (void)call(p,MARVEL_PK_FORCE_NET_SYNC_FLAG,f.authority,0.0f);
        if (f.secondary_exists&&f.secondary_living) {
            event(p,MARVEL_PK_LIVE_RESERVE_TAKEOVER);
            (void)call(p,MARVEL_PK_SWITCH_HERO_KO,f.next_hero_index,0.0f);
        }
    } else if (p->phase==MARVEL_PLAYER_KD_SWAPOUT) {
        if (call(p,MARVEL_PK_SWAPOUT_TICK,0,dt)) event(p,MARVEL_PK_SWAPOUT_FINISH);
    }
    return true;
}

bool marvel_player_kd_post_tick(MarvelPlayerKD *p,MarvelSoloBody *b)
{
    if (!p||!b) return false;
    if (p->phase!=MARVEL_PLAYER_KD_FALL||!p->started) return true;
    const float x=b->camera_collision.x!=0.0f?b->camera_collision.x:b->terrain_collision.x;
    const float y=b->camera_collision.y!=0.0f?b->camera_collision.x:b->terrain_collision.y;
    if (x!=0.0f&&b->max_speed.x!=0.0f&&sign(b->max_speed.x)==-sign(x)) {
        b->speed.x=-b->speed.x;b->max_speed.x=-b->max_speed.x;
        if (fabsf(b->speed.x)>100.0f) event(p,MARVEL_PK_SOUND_BOUNCE);
    } else if (y!=0.0f&&b->max_speed.y!=0.0f&&sign(b->max_speed.y)==-sign(y)) {
        b->speed.y=-b->speed.y;b->max_speed.y=-b->max_speed.y;
    }
    if (p->mirror_pending) {
        if (p->mirror_wait) p->mirror_wait=false;
        else {
            if (b->terrain_collision.x!=0.0f) event(p,MARVEL_PK_KD_MIRROR_QUERY);
            p->mirror_pending=false;
        }
    }
    return true;
}
