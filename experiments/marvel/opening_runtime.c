#include "opening_runtime.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "animation_step.c"
#include "combat_overlap.c"
#include "single_hit.c"
#include "enemy_range.c"
#include "enemy_seek.c"

enum Phase { ACT_IDLE, ACT_STRIKE, ACT_HURT, ACT_KO };
typedef struct Animator {
    const OpeningClip *clip;
    size_t frame;
    float remaining;
    bool finished;
} Animator;

typedef struct OpeningActor {
    OpeningVec3 p,v,accel,cap;
    Animator art;
    enum Phase phase;
    int32_t hp;
    float freeze,hurt,floor_z,push_x,push_y;
    bool grounded,face_left,pending_push;
    uint32_t attack_id,hit_ids[64];
    size_t hit_count;
} OpeningActor;

struct OpeningRuntime {
    OpeningRuntimeConfig cfg;
    OpeningActor hero,bug;
    MarvelWallBug wall;
    MarvelBugKo ko;
    uint32_t tick;
    enum OpeningRow row;
    float intro_elapsed, intro_spawn_time, intro_done_time, row_timer;
    float edge_buffer, enemy_pick, enemy_cooldown, attack_held_time;
    bool button_was_held;
    bool player_spawned,player_has_control, camera_owned, camera_permitted, bug_entered,
         bug_blocks, slot_held, intro_over, ko_grounded, ko_bounced;
    const char *error;
};

static const float frame_seconds=1.0f/60.0f;

static bool positive(float x){return isfinite(x) && x>0;}
static bool finite_point(OpeningVec3 p)
{
    return isfinite(p.x) && isfinite(p.y) && isfinite(p.z) &&
           fabsf(p.x)<16000 && fabsf(p.y)<16000 && fabsf(p.z)<16000;
}

static bool difference_finite(OpeningVec3 a, OpeningVec3 b)
{
    return finite_point(a) && finite_point(b) && a.x!=b.x;
}

static bool clip_valid(const OpeningClip *c)
{
    if (!c->count || c->count>OPENING_CLIP_LIMIT)
        return false;
    for (unsigned i=0;i<c->count;i++)
        if (!positive(c->duration[i]) || c->duration[i]>4 ||
            c->hurt[i].w<0 || c->hurt[i].h<0 ||
            c->attack[i].w<0 || c->attack[i].h<0)
            return false;
    return true;
}

static OpeningVec3 from_wall(MarvelWallVec v){return (OpeningVec3){v.x,v.y,v.z};}
static MarvelWallVec to_wall(OpeningVec3 v){return (MarvelWallVec){v.x,v.y,v.z};}
static OpeningVec3 from_ko(MarvelBugKoVec v){return (OpeningVec3){v.x,v.y,v.z};}

static void animate(OpeningActor *a, const OpeningClip *c)
{
    a->art=(Animator){c,0,c && c->count ? c->duration[0] : 0,!c || !c->count};
}

static void advance_art(OpeningActor *a, bool repeat)
{
    Animator *p=&a->art;
    if (p->finished || !p->clip)
        return;
    enum MarvelFrameStep s=marvel_step_forward(p->clip->duration,p->clip->count,
                                             &p->frame,&p->remaining,frame_seconds,1);
    if (s==MARVEL_FRAME_END || s==MARVEL_FRAME_INVALID) {
        if (repeat)
            animate(a,p->clip);
        else
            p->finished=true;
    }
}

static bool fail(OpeningRuntime *s,const char *why)
{
    s->error=why;
    return false;
}
const char *opening_runtime_error(const OpeningRuntime *s){return s?s->error:"no scene";}

OpeningRuntime *opening_runtime_create(const OpeningRuntimeConfig *cfg)
{
    if (!cfg || !cfg->terrain.cells ||
        !difference_finite(cfg->authored.player_spawn,cfg->authored.player_intro_destination) ||
        !finite_point(cfg->authored.wall_bug_origin) || !cfg->authored.player_max_hp ||
        !cfg->authored.bug_max_hp || !cfg->authored.light_damage ||
        !positive(cfg->authored.solo_walk_rate) || !positive(cfg->authored.solo_walk_acceleration) ||
        !positive(cfg->authored.player_intro_seconds) ||
        !positive(cfg->bug_speed) || !positive(cfg->bug_accel) || !positive(cfg->bug_damage) ||
        !positive(cfg->hero_buffer_seconds) || !positive(cfg->freeze_hit) ||
        !positive(cfg->hero_depth) || !positive(cfg->bug_depth) ||
        !positive(cfg->hero_strike_depth) || !positive(cfg->bug_strike_depth) ||
        !positive(cfg->hurt_hero) || !positive(cfg->hurt_bug) ||
        !positive(cfg->enemy_pick_delay) || !positive(cfg->enemy_reach) ||
        !positive(cfg->player_reach) || !positive(cfg->push_strength) || !positive(cfg->push_decel) ||
        !positive(cfg->intro_row_delay) || !cfg->ko.knockdown_on_ko || !cfg->ko.allow_bounce ||
        !clip_valid(&cfg->hero_idle) || !clip_valid(&cfg->hero_light) || !clip_valid(&cfg->hero_hurt) ||
        !clip_valid(&cfg->bug_idle) || !clip_valid(&cfg->bug_light) || !clip_valid(&cfg->bug_hurt))
        return NULL;
    for (size_t i=1;i<7;++i)
        if (!clip_valid(&cfg->wall_clips[i]))
            return NULL;
    for (size_t i=1;i<5;++i)
        if (!clip_valid(&cfg->ko_clips[i]))
            return NULL;
    for (unsigned i=0;i<6;++i)
        if (!positive(cfg->authored.intro_wait_seconds[i]))
            return NULL;
    OpeningRuntime *s=calloc(1,sizeof *s);
    if (!s)
        return NULL;
    s->cfg=*cfg;
    s->row=OPENING_ROW_NONE;
    s->camera_permitted=true;
    for (unsigned i=0;i<6;++i) {
        s->intro_done_time+=cfg->authored.intro_wait_seconds[i];
        if (i<4)
            s->intro_spawn_time+=cfg->authored.intro_wait_seconds[i];
    }
    s->hero.hp=cfg->authored.player_max_hp;
    s->bug.hp=cfg->authored.bug_max_hp;
    s->hero.p=cfg->authored.player_spawn;
    s->bug.p=cfg->authored.wall_bug_origin;
    s->bug.face_left=!cfg->wall.facing_right;
    s->hero.grounded=true;
    animate(&s->hero,&s->cfg.hero_idle);
    if (!marvel_wall_bug_init(&s->wall,&s->cfg.wall) ||
        !marvel_wall_bug_prepare(&s->wall) ||
        !marvel_bug_ko_init(&s->ko,s->cfg.ko)){
        free(s);
        return NULL;
    }
    animate(&s->bug,&s->cfg.wall_clips[s->wall.clip]);
    return s;
}

void opening_runtime_destroy(OpeningRuntime *s){free(s);}

void opening_runtime_allow_camera(OpeningRuntime *s,bool permit)
{
    if (s) s->camera_permitted=permit;
}

static OpeningVec3 mix_position(OpeningVec3 a, OpeningVec3 b, float t)
{
    return (OpeningVec3){a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
}

/* This headless setup interprets the authored spawn and translation data;
 * moving camera artwork, unrelated cast/audio and retail render timing are
 * outside this contract. Active camera bounds are supplied in cfg. */
static void intro_pass(OpeningRuntime *s,bool ready)
{
    if (s->intro_over || !ready)
        return;
    s->intro_elapsed+=frame_seconds;
    if (s->intro_elapsed>=s->intro_spawn_time) {
        s->player_spawned=true;
        float t=fminf(1,(s->intro_elapsed-s->intro_spawn_time)/s->cfg.authored.player_intro_seconds);
        /* Intro Player0 authored interpolation is linear. */
        s->hero.p=mix_position(s->cfg.authored.player_spawn,
                              s->cfg.authored.player_intro_destination,t);
    }
    if (s->intro_elapsed>=s->intro_done_time) {
        s->intro_over=true;
        s->player_has_control=s->player_spawned;
    }
}

static void sync_wall(OpeningRuntime *s,uint32_t events)
{
    if (events&MARVEL_WALL_EVENT_CLIP_CHANGED)
        animate(&s->bug,&s->cfg.wall_clips[s->wall.clip]);
    if (events&(MARVEL_WALL_EVENT_LAUNCH|MARVEL_WALL_EVENT_LANDED|MARVEL_WALL_EVENT_ENTER_COMBAT)) {
        s->bug.p=from_wall(s->wall.position);
        s->bug.v=from_wall(s->wall.velocity);
        s->bug.accel=from_wall(s->wall.acceleration);
        s->bug.cap=from_wall(s->wall.max_speed);
    }
}

/* Runs at the start of the controlled local scene tick. The first block
 * cannot be acquired during takeover. Only its normal row 2 issues #36. */
static bool camera_wave_pass(OpeningRuntime *s,uint32_t *events)
{
    if (!s->intro_over)
        return true;
    if (!s->camera_owned) {
        if (!s->camera_permitted) return true;
        s->camera_owned=true;
        s->row=OPENING_ROW_INTRO;
        s->row_timer=s->cfg.intro_row_delay;
        *events|=OPENING_BLOCK_ACQUIRED;
        return true;
    }
    s->row_timer-=frame_seconds;
    if (!s->camera_permitted)
        return true;
    if (s->row==OPENING_ROW_INTRO) {
        /* In this authored ordering takeover has finished by block
         * admission. Sole row-0 cutscene no longer blocks; force the
         * positive wait latched when that empty-of-blockers row starts. */
        if (s->row_timer>0)
            return true;
        s->row=OPENING_ROW_CROWD;
        s->row_timer=0;
        *events|=OPENING_CUTSCENE_CLEAR;
    } else if (s->row==OPENING_ROW_CROWD) {
        s->row=OPENING_ROW_WALL_BUG;
        s->row_timer=0;
        s->bug_blocks=true;
        uint32_t event=marvel_wall_bug_camera_wave_start(&s->wall);
        if (!(event&MARVEL_WALL_EVENT_LAUNCH))
            return fail(s,"camera-owned wall trigger failed");
        sync_wall(s,event);
        *events|=OPENING_ISSUED_WALL_TRIGGER;
    } else if (s->row==OPENING_ROW_WALL_BUG && !s->bug_blocks) {
        if (!s->ko_grounded || !s->ko_bounced)
            return fail(s,"wall row cannot clear without completed grounded KO");
        s->row=OPENING_ROW_TROUBLE;
        s->row_timer=0;
        *events|=OPENING_WAVE_CLEARED_BY_KO;
    }
    return true;
}

static float approach_value(float x,float target,float amount)
{
    if (x<target) return fminf(target,x+amount);
    if (x>target) return fmaxf(target,x-amount);
    return x;
}

static void cap_planar(OpeningActor *a,float x,float y,float rate,float acceleration)
{
    const float mag=sqrtf(x*x+y*y);
    a->cap.x=mag>0 ? rate*x/mag : 0;
    a->cap.y=mag>0 ? rate*y/mag : 0;
    a->accel.x=acceleration;
    a->accel.y=acceleration;
}

/* The wall action uses the magnitude of acceleration (or deceleration
 * when overspeed), with sign toward cap and a clamp on overshoot. Its
 * unmodified authored fields use equal acceleration/deceleration.
 * Scene physics blends and stock runtime timing still need observation. */
static float wall_base_speed(float speed,float accel,float cap,float dt)
{
    float amount=fabsf(accel)*dt;
    return amount==0 ? cap : approach_value(speed,cap,amount);
}

static bool body_step(OpeningRuntime *s,OpeningActor *a,OpeningBody body,bool camera,bool wall_launch)
{
    const float dt=frame_seconds;
    a->v.x=wall_launch ? wall_base_speed(a->v.x,a->accel.x,a->cap.x,dt) :
                         approach_value(a->v.x,a->cap.x,fabsf(a->accel.x)*dt);
    a->v.y=wall_launch ? wall_base_speed(a->v.y,a->accel.y,a->cap.y,dt) :
                         approach_value(a->v.y,a->cap.y,fabsf(a->accel.y)*dt);
    if (!a->grounded || a->v.z>0) {
        a->v.z=wall_launch ? wall_base_speed(a->v.z,a->accel.z,a->cap.z,dt) :
                             approach_value(a->v.z,a->cap.z,fabsf(a->accel.z)*dt);
        a->grounded=false;
    } else {
        a->v.z=0;
    }
    OpeningVec3 p={a->p.x+a->v.x*dt,a->p.y+a->v.y*dt,a->p.z+a->v.z*dt};
    if (!finite_point(p))
        return fail(s,"actor left numeric bounds");
    if (a->grounded) {
        OpeningVec3 result;
        OpeningGroundResult g=opening_terrain_step(&s->cfg.terrain,body,
            camera?&s->cfg.combat_camera:NULL,true,a->p,p,&result);
        if (g==OPENING_GROUND_INVALID || g==OPENING_GROUND_OUTSIDE)
            return fail(s,"unverified grounded space");
        a->p=result;
        if (g!=OPENING_GROUND_OK) a->v.x=a->v.y=0;
        return true;
    }
    float floor;
    OpeningGroundResult g=opening_terrain_floor(&s->cfg.terrain,body,p.x,p.y,&floor);
    if (g==OPENING_GROUND_OK && p.z<=floor && a->v.z<=0) {
        p.z=floor;
        a->floor_z=floor;
        a->v.z=0;
        a->grounded=true;
    } else if (a->v.z<=0 && p.z<=0) {
        return fail(s,"no verified floor at descending contact");
    }
    a->p=p;
    return true;
}

static void set_idle(OpeningActor *a,const OpeningClip *idle)
{
    a->phase=ACT_IDLE;
    animate(a,idle);
}

static bool set_strike(OpeningActor *a,const OpeningClip *light)
{
    if (a->attack_id==UINT32_MAX)
        return false;
    ++a->attack_id;
    a->phase=ACT_STRIKE;
    a->cap.x=a->cap.y=0;
    animate(a,light);
    return true;
}

static void tick_hurt_shove(OpeningActor *a)
{
    if (a->pending_push) {
        a->v.x=a->push_x;
        a->v.y=a->push_y;
        a->pending_push=false;
    }
}

static void sample_hero(OpeningRuntime *s, OpeningInput in,bool frozen)
{
    OpeningActor *a=&s->hero;
    if (in.attack_pressed && s->player_has_control)
        s->edge_buffer=s->cfg.hero_buffer_seconds;
    else
        /* Ordinary per-actor hit freeze is not scene-wide freeze. */
        s->edge_buffer=fmaxf(0,s->edge_buffer-frame_seconds);
    if (!s->player_has_control || frozen || a->phase==ACT_KO)
        return;
    we_are_neutral:
    if (a->phase==ACT_HURT) {
        tick_hurt_shove(a);
        a->hurt-=frame_seconds;
        if (a->hurt<=0) set_idle(a,&s->cfg.hero_idle);
        else return;
    }
    if (a->phase==ACT_STRIKE) {
        if (a->art.finished) {
            set_idle(a,&s->cfg.hero_idle);
            goto we_are_neutral;
        }
        return;
    }
    cap_planar(a,(float)in.horizontal,(float)in.vertical,
               s->cfg.authored.solo_walk_rate,s->cfg.authored.solo_walk_acceleration);
    if (in.horizontal)
        a->face_left=in.horizontal<0;
    /* Neutral basic-repeat path only: no alternate held/combo/special
     * route is claimed. Early held direction keeps walking. */
    if (s->edge_buffer>0 && a->grounded && !in.horizontal && !in.vertical) {
        s->edge_buffer=0;
        if (!set_strike(a,&s->cfg.hero_light))
            s->error="hero attack ID exhausted";
    }
}

static bool sync_ko(OpeningRuntime *s,MarvelBugKoReply r)
{
    OpeningActor *a=&s->bug;
    if (r.events&MARVEL_BUG_KO_FALL_WATCHDOG)
        return fail(s,"fall watchdog is not a grounded KO proof");
    if (r.events&MARVEL_BUG_KO_BOUNCED) {
        if (!a->grounded || a->p.z!=a->floor_z)
            return fail(s,"KO bounced without verified floor contact");
        s->ko_bounced=true;
    }
    if (r.events&MARVEL_BUG_KO_ENTER_DOWN) {
        if (!s->ko_bounced || !a->grounded || a->p.z!=a->floor_z)
            return fail(s,"KO Down requires completed verified landing");
        s->ko_grounded=true;
    }
    if (r.events&MARVEL_BUG_KO_RELEASE_RING)
        s->slot_held=false;
    if (r.events&MARVEL_BUG_KO_LETHAL_ACCEPTED) {
        a->phase=ACT_KO;
        a->pending_push=false;
        a->freeze=r.freeze_duration;
        a->cap.x=a->cap.y=0;
    }
    if (r.events&MARVEL_BUG_KO_MOTION) {
        a->v=from_ko(r.velocity);
        a->accel=from_ko(r.acceleration);
        a->cap=from_ko(r.target_velocity);
        if (a->v.z>0)
            a->grounded=false;
    }
    if (r.events&MARVEL_BUG_KO_PLAY_CLIP)
        animate(a,&s->cfg.ko_clips[r.clip]);
    if (r.events&MARVEL_BUG_KO_WAVE_UNBLOCKED) {
        if (!s->ko_grounded)
            return fail(s,"unblock without grounded KO is not a clear");
        s->bug_blocks=false;
    }
    return true;
}

static bool tick_bug(OpeningRuntime *s,bool frozen)
{
    OpeningActor *a=&s->bug;
    OpeningActor *hero=&s->hero;
    if (!s->bug_entered)
        return true;
    if (a->phase==ACT_KO) {
        MarvelBugKoSample sample={a->p.z,a->floor_z,a->v.z,a->cap.z,a->grounded,
                                  frozen,false,s->ko.clip,a->art.finished};
        return sync_ko(s,marvel_bug_ko_tick(&s->ko,frame_seconds,sample));
    }
    if (frozen)
        return true;
    s->enemy_pick-=frame_seconds;
    if (a->phase==ACT_HURT) {
        tick_hurt_shove(a);
        a->hurt-=frame_seconds;
        if (a->hurt>0)
            return true;
        set_idle(a,&s->cfg.bug_idle);
    }
    if (a->phase==ACT_STRIKE) {
        if (a->art.finished) {
            set_idle(a,&s->cfg.bug_idle);
            s->enemy_cooldown=s->cfg.enemy_cooldown_after;
        } else {
            return true;
        }
    }
    if (hero->hp<=0 || !s->player_spawned) {
        cap_planar(a,0,0,s->cfg.bug_speed,s->cfg.bug_accel);
        return true;
    }
    a->face_left=hero->p.x<a->p.x;
    const float mirror=a->face_left ? 1.0f : -1.0f;
    float slot;
    if (!marvel_enemy_right_close_slot(mirror*a->p.x,mirror*hero->p.x,s->cfg.player_reach,
                                     16,s->cfg.enemy_reach,16,0,&slot))
        return fail(s,"controlled normal slot rejected");
    slot*=mirror;
    MarvelPoint2 target={hero->p.x,hero->p.y-hero->p.z}, seek={slot,target.y};
    MarvelPoint2 xy={a->p.x,a->p.y-a->p.z};
    bool at_slot=marvel_enemy_seek_close(xy,seek);
    bool in_range=marvel_enemy_straight_attack_range(xy,target,seek,
                                                    s->cfg.enemy_reach,s->cfg.player_reach);
    /* One active target, no contending enemy. Test config pins the ordinary
     * non-blocking, right/left close Attack1 choice when it is admissible. */
    if (s->enemy_pick<=0 && !s->slot_held) {
        s->slot_held=true;
        s->enemy_pick=s->cfg.enemy_pick_delay;
    }
    if (s->slot_held && at_slot && in_range && a->grounded &&
        s->enemy_cooldown<=0) {
        if (!set_strike(a,&s->cfg.bug_light))
            return fail(s,"Bug attack ID exhausted");
    } else {
        cap_planar(a,seek.x-xy.x,seek.y-xy.y,s->cfg.bug_speed,s->cfg.bug_accel);
    }
    return true;
}

static MarvelCombatBox project_actor(const OpeningActor *a,OpeningBox b,
                                     float depth,uint32_t id)
{
    int32_t x=(int32_t)a->p.x+(a->face_left ? -(int32_t)b.w-b.x : b.x);
    int32_t y=(int32_t)(a->p.y-a->p.z)+b.y;
    return (MarvelCombatBox){x,y,b.w,b.h,a->p.y,a->p.y-depth,a->p.y+depth,1,id,
                            b.w>0 && b.h>0};
}

static void ordinary_hurt(OpeningRuntime *s,OpeningActor *victim,
                          OpeningActor *attacker,bool is_bug)
{
    const float facing=attacker->face_left?-1.0f:1.0f;
    const float delta=victim->p.x-attacker->p.x;
    /* Spider Attack1 uses attacker facing; Bug Attack1 uses relative
     * horizontal position with a facing tie-break. Neither pushes in Y. */
    const float dx=is_bug || delta==0 ? facing : (delta<0 ? -1.0f : 1.0f);
    victim->phase=ACT_HURT;
    victim->freeze=fmaxf(s->cfg.freeze_hit,victim->freeze);
    attacker->freeze=fmaxf(s->cfg.freeze_hit,attacker->freeze);
    victim->hurt=is_bug?s->cfg.hurt_bug:s->cfg.hurt_hero;
    victim->v.x=victim->v.y=0;
    victim->push_x=dx*s->cfg.push_strength;
    victim->push_y=0;
    victim->pending_push=true;
    cap_planar(victim,0,0,0,s->cfg.push_decel);
    animate(victim,is_bug?&s->cfg.bug_hurt:&s->cfg.hero_hurt);
}

static bool attempt_attack(OpeningRuntime *s,bool bug_attack,OpeningWitness *w)
{
    OpeningActor *a=bug_attack?&s->bug:&s->hero;
    OpeningActor *v=bug_attack?&s->hero:&s->bug;
    if (!s->bug_entered || !s->player_has_control || a->hp<=0 || v->hp<=0 ||
        a->phase!=ACT_STRIKE || !a->art.clip || !v->art.clip ||
        a->art.finished || a->freeze>0)
        return true;
    const OpeningBox offense=a->art.clip->attack[a->art.frame], hurt=v->art.clip->hurt[v->art.frame];
    MarvelCombatBox attacker=project_actor(a,offense,bug_attack?s->cfg.bug_strike_depth:s->cfg.hero_strike_depth,
                                          bug_attack?2:1);
    MarvelCombatBox target=project_actor(v,hurt,bug_attack?s->cfg.hero_depth:s->cfg.bug_depth,
                                        bug_attack?1:2);
    if (!marvel_combat_overlap(attacker,target,true))
        return true;
    const int32_t before=v->hp;
    MarvelHitVictim hv={before,false,true,v->hit_ids,v->hit_count,64};
    int32_t damage=0;
    enum MarvelHitStatus res=marvel_accept_single_hit(&hv,a->attack_id,
                          bug_attack?s->cfg.bug_damage:s->cfg.authored.light_damage,&damage);
    if (res==MARVEL_HIT_INVALID)
        return fail(s,"single-hit bookkeeping refused candidate");
    v->hit_count=hv.used;
    v->hp=hv.hp;
    if (damage<=0)
        return true;
    if (bug_attack)
        w->player_hit=true;
    else
        w->bug_hit=true;
    if (v->hp>0) {
        if (!bug_attack && v->phase==ACT_STRIKE)
            s->enemy_cooldown=s->cfg.enemy_cooldown_after;
        ordinary_hurt(s,v,a,!bug_attack);
        return true;
    }
    if (bug_attack) {
        v->phase=ACT_KO;
        return true; /* stopped scenario: no player-life recovery path */
    }
    /* This lethal branch is Spider Attack1; keep its authored horizontal
     * direction, independent of the victim's slight lane offset. */
    const float nx=a->face_left?-1.0f:1.0f;
    MarvelBugKoReply effect=marvel_bug_ko_confirm_hit(&s->ko,
          (MarvelBugKoHit){(unsigned)before,0,(unsigned)damage,nx,0,s->cfg.freeze_hit,true,true});
    if (!(effect.events&MARVEL_BUG_KO_LETHAL_ACCEPTED))
        return fail(s,"KO rejected confirmed lethal damage");
    a->freeze=fmaxf(a->freeze,s->cfg.freeze_hit);
    return sync_ko(s,effect);
}

static enum OpeningPose actor_pose(const OpeningRuntime *s,bool bug)
{
    const OpeningActor *a=bug?&s->bug:&s->hero;
    if (a->phase==ACT_STRIKE) return OPENING_POSE_ATTACK;
    if (a->phase==ACT_HURT) return OPENING_POSE_HURT;
    if (!bug) return a->phase==ACT_KO?OPENING_POSE_DOWN:OPENING_POSE_IDLE;
    if (a->phase==ACT_KO) {
        switch (s->ko.clip) {
        case MARVEL_BUG_KO_CLIP_ASCENDING:return OPENING_POSE_KO_ASCEND;
        case MARVEL_BUG_KO_CLIP_DESCENDING:return OPENING_POSE_KO_DESCEND;
        case MARVEL_BUG_KO_CLIP_BOUNCE:return OPENING_POSE_KO_BOUNCE;
        case MARVEL_BUG_KO_CLIP_DOWN:return OPENING_POSE_DOWN;
        default:return OPENING_POSE_IDLE;
        }
    }
    if (s->bug_entered) return OPENING_POSE_IDLE;
    switch (s->wall.clip) {
    case MARVEL_WALL_CLIP_SPAWN_WALL:return OPENING_POSE_WALL_SPAWN;
    case MARVEL_WALL_CLIP_FALL:return OPENING_POSE_WALL_FALL;
    case MARVEL_WALL_CLIP_JUMP_UP:return OPENING_POSE_JUMP_UP;
    case MARVEL_WALL_CLIP_JUMP_APEX:return OPENING_POSE_JUMP_APEX;
    case MARVEL_WALL_CLIP_JUMP_DOWN:return OPENING_POSE_JUMP_DOWN;
    case MARVEL_WALL_CLIP_LAND:return OPENING_POSE_LAND;
    default:return OPENING_POSE_IDLE;
    }
}

bool opening_runtime_tick(OpeningRuntime *s,OpeningInput in,bool intro_ready,OpeningWitness *w)
{
    if (!s || !w || s->error || s->tick==UINT32_MAX)
        return false;
    if (in.horizontal<-1 || in.horizontal>1 || in.vertical<-1 || in.vertical>1 ||
        (in.attack_pressed && !in.attack_held))
        return fail(s,"invalid controller sample");
    if (s->player_has_control) {
        if (in.attack_pressed && s->button_was_held)
            return fail(s,"duplicate attack edge without release");
        s->attack_held_time=in.attack_held ? s->attack_held_time+frame_seconds : 0;
        if (s->attack_held_time>=.3f)
            return fail(s,"held heavy attack outside the opening light-tap fixture");
    }
    s->button_was_held=in.attack_held;
    *w=(OpeningWitness){0};
    ++s->tick;
    intro_pass(s,intro_ready);
    if (!camera_wave_pass(s,&w->transitions))
        return false;

    bool hero_frozen=s->hero.freeze>0,bug_frozen=s->bug.freeze>0;
    if (!hero_frozen)
        advance_art(&s->hero,s->hero.phase==ACT_IDLE);
    if (!bug_frozen)
        advance_art(&s->bug,s->bug.phase==ACT_IDLE &&
                   s->wall.phase!=MARVEL_WALL_BUG_LANDING);
    sample_hero(s,in,hero_frozen);
    bool previously_grounded_ko=s->ko_grounded;
    if (s->error || !tick_bug(s,bug_frozen))
        return false;
    if (s->ko_grounded && !previously_grounded_ko)
        w->transitions|=OPENING_GROUNDED_KO;
    s->enemy_cooldown-=frame_seconds;
    /* Stock Character ticks art/state, then its Freezable; physics and
     * the scene's attack scan follow. Newly accepted freezes are not
     * decremented on the hit tick. */
    if (hero_frozen) s->hero.freeze=fmaxf(0,s->hero.freeze-frame_seconds);
    if (bug_frozen) s->bug.freeze=fmaxf(0,s->bug.freeze-frame_seconds);

    /* The nested wall state normally sees the previous collision sample:
     * actor FSM first, then the world physics. No shortcut from the current
     * tick's unprocessed coordinate to the Land clip. */
    if (s->wall.phase==MARVEL_WALL_BUG_AIRBORNE) {
        uint32_t step=marvel_wall_bug_after_collision(&s->wall,
             (MarvelWallBugPhysicsSample){to_wall(s->bug.p),to_wall(s->bug.v),true,
                                         s->bug.grounded,s->bug.art.finished});
        sync_wall(s,step);
    } else if (s->wall.phase==MARVEL_WALL_BUG_LANDING) {
        uint32_t finish=marvel_wall_bug_land_tick(&s->wall,s->bug.art.finished);
        sync_wall(s,finish);
        if (finish&MARVEL_WALL_EVENT_ENTER_COMBAT) {
            s->bug_entered=true;
            s->enemy_cooldown=s->cfg.enemy_cooldown_first;
            s->enemy_pick=0;
            set_idle(&s->bug,&s->cfg.bug_idle);
            w->transitions|=OPENING_COMBAT_ENTERED;
        }
    }
    if (s->player_has_control && s->hero.phase!=ACT_KO && s->hero.freeze<=0 &&
        !body_step(s,&s->hero,s->cfg.hero_body,true,false))
        return false;
    const bool wall_air=s->wall.phase==MARVEL_WALL_BUG_AIRBORNE;
    if (wall_air || (s->bug_entered && s->bug.freeze<=0 && marvel_bug_ko_body_active(&s->ko))) {
        if (!body_step(s,&s->bug,s->cfg.bug_body,s->bug_entered,wall_air))
            return false;
    }
    bool first=s->cfg.enemy_first_in_tie;
    if (!attempt_attack(s,first,w) || !attempt_attack(s,!first,w))
        return false;
    w->tick=s->tick;
    w->row=s->row;
    w->camera_block_owned=s->camera_owned && s->camera_permitted;
    w->player_has_control=s->player_has_control && s->hero.phase==ACT_IDLE && s->hero.freeze<=0;
    w->bug_is_blocking=s->bug_blocks;
    w->bug_grounded=s->bug.grounded;
    w->landed=s->wall.phase>=MARVEL_WALL_BUG_LANDING;
    w->hit_frozen=s->hero.freeze>0 || s->bug.freeze>0;
    w->bug_ko=s->bug.phase==ACT_KO;
    w->wave_remaining=fmaxf(0,s->row_timer);
    w->player_hp=(uint16_t)s->hero.hp;
    w->bug_hp=(uint16_t)s->bug.hp;
    w->blocker_count=(uint8_t)(s->bug_blocks?1:0);
    w->ko_grounded=s->ko_grounded;
    w->ko_bounced=s->ko_bounced;
    w->hero_spawned=s->player_spawned;
    w->bug_visible=s->ko.visible && marvel_bug_ko_body_active(&s->ko);
    w->hero_face_left=s->hero.face_left;
    w->bug_face_left=s->bug.face_left;
    w->hero_pose=actor_pose(s,false);
    w->bug_pose=actor_pose(s,true);
    w->hero_attacking=s->hero.phase==ACT_STRIKE;
    w->bug_attacking=s->bug.phase==ACT_STRIKE;
    w->hero_attack_frame=(uint8_t)s->hero.art.frame;
    w->bug_attack_frame=(uint8_t)s->bug.art.frame;
    w->hero=s->hero.p;
    w->bug=s->bug.p;
    return true;
}
