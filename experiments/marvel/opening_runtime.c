#include "opening_runtime.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "animation_step.c"
#include "combat_overlap.c"
#include "single_hit.c"
#include "enemy_range.c"
#include "enemy_seek.c"
#include "enemy_dropin.c"

enum Phase { ACT_IDLE, ACT_STRIKE, ACT_HURT, ACT_KO, ACT_BLOCK };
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
    bool grounded,face_left,pending_push,freeze_just_started;
    uint32_t attack_id,hit_ids[64];
    size_t hit_count;
} OpeningActor;

typedef struct OpeningFoe {
    OpeningActor actor;
    MarvelWallBug wall;
    MarvelDropIn drop;
    MarvelLateSpawn late;
    MarvelLateClip late_clip;
    MarvelBugKo ko;
    struct MarvelBugBlock guard_state;
    float enemy_pick, enemy_cooldown;
    bool active, entered, blocks, has_target, slot_held, ko_grounded, ko_bounced;
    bool playfield_restored, seen_first_land;
    unsigned identity,spawn_landings;
} OpeningFoe;

struct OpeningRuntime {
    OpeningRuntimeConfig cfg;
    OpeningActor hero;
    OpeningFoe foe[OPENING_FOE_LIMIT];
    uint32_t tick;
    enum OpeningRow row;
    float intro_elapsed, intro_spawn_time, intro_done_time, row_timer;
    float edge_buffer, attack_held_time, dialogue_elapsed;
    bool button_was_held, player_spawned, player_has_control, camera_owned,
         camera_permitted, intro_over, audio_ready,
         dialogue_active, dialogue_started, dialogue_finished, block_done, camera_released;
    const char *error;
    OpeningVec3 failed_contact;
    unsigned failed_actor;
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
bool opening_runtime_failed_contact(const OpeningRuntime *s,OpeningVec3 *position,unsigned *actor)
{
    if (!s || !s->failed_actor || !position || !actor) return false;
    *position=s->failed_contact;*actor=s->failed_actor;return true;
}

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
    if (cfg->continue_after_wall &&
        (!positive(cfg->drop_camera_height) || !positive(cfg->row4_timeout) ||
         !positive(cfg->row6_timeout) || !positive(cfg->passive_voice_wait) ||
         !cfg->drop_hp[0] || !cfg->drop_hp[1] ||
         !finite_point(cfg->drop_origin[0]) || !finite_point(cfg->drop_origin[1]) ||
         cfg->drop_origin[0].z!=0 || cfg->drop_origin[1].z!=0 ||
         cfg->drop_origin[0].x==cfg->drop_origin[1].x ||
         !clip_valid(&cfg->drop_fall) || !clip_valid(&cfg->drop_land)))
        return NULL;
    if (cfg->continue_until_unlock) {
        if (!cfg->continue_after_wall || cfg->terrain.cols<64 || !positive(cfg->row12_timeout))
            return NULL;
        for (unsigned i=0;i<3;++i) {
            MarvelLateSpawn validation;
            if (!finite_point(cfg->late_origin[i]) || !cfg->late_hp[i] ||
                !marvel_late_spawn_init(&validation,&cfg->late_cfg[i]))
                return NULL;
        }
    }
    if (cfg->enable_reactive_guard &&
        (!clip_valid(&cfg->bug_guard_clip) || !positive(cfg->guard.duration) ||
         !positive(cfg->guard.preventive_period) || !positive(cfg->guard.incoming_chance) ||
         !positive(cfg->guard.incoming_max_distance) || !isfinite(cfg->reactive_guard_draw) ||
         cfg->reactive_guard_draw<0 || cfg->reactive_guard_draw>1))
        return NULL;
    OpeningRuntime *s=calloc(1,sizeof *s);
    if (!s)
        return NULL;
    s->cfg=*cfg;
    s->row=OPENING_ROW_NONE;
    s->camera_permitted=true;
    s->audio_ready=true;
    for (unsigned i=0;i<OPENING_FOE_LIMIT;++i) {
        s->foe[i].identity=i+2;
        s->foe[i].actor.attack_id=(i+1u)<<24;
        marvel_bug_block_reset(&s->foe[i].guard_state,&cfg->guard);
    }
    for (unsigned i=0;i<6;++i) {
        s->intro_done_time+=cfg->authored.intro_wait_seconds[i];
        if (i<4)
            s->intro_spawn_time+=cfg->authored.intro_wait_seconds[i];
    }
    s->hero.hp=cfg->authored.player_max_hp;
    s->foe[0].actor.hp=cfg->authored.bug_max_hp;
    s->hero.p=cfg->authored.player_spawn;
    s->foe[0].actor.p=cfg->authored.wall_bug_origin;
    s->foe[0].actor.face_left=!cfg->wall.facing_right;
    s->hero.grounded=true;
    animate(&s->hero,&s->cfg.hero_idle);
    if (!marvel_wall_bug_init(&s->foe[0].wall,&s->cfg.wall) ||
        !marvel_wall_bug_prepare(&s->foe[0].wall) ||
        !marvel_bug_ko_init(&s->foe[0].ko,s->cfg.ko)){
        free(s);
        return NULL;
    }
    animate(&s->foe[0].actor,&s->cfg.wall_clips[s->foe[0].wall.clip]);
    return s;
}

void opening_runtime_destroy(OpeningRuntime *s){free(s);}

void opening_runtime_allow_camera(OpeningRuntime *s,bool permit)
{
    if (s) s->camera_permitted=permit;
}
void opening_runtime_audio_ready(OpeningRuntime *s,bool ready)
{
    if (s) s->audio_ready=ready;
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
        animate(&s->foe[0].actor,&s->cfg.wall_clips[s->foe[0].wall.clip]);
    if (events&(MARVEL_WALL_EVENT_LAUNCH|MARVEL_WALL_EVENT_LANDED|MARVEL_WALL_EVENT_ENTER_COMBAT)) {
        s->foe[0].actor.p=from_wall(s->foe[0].wall.position);
        s->foe[0].actor.v=from_wall(s->foe[0].wall.velocity);
        s->foe[0].actor.accel=from_wall(s->foe[0].wall.acceleration);
        s->foe[0].actor.cap=from_wall(s->foe[0].wall.max_speed);
    }
}

static unsigned wave_blockers(const OpeningRuntime *s)
{
    unsigned count=0;
    for (unsigned i=0;i<OPENING_FOE_LIMIT;++i)
        count+=s->foe[i].active && s->foe[i].blocks;
    return count;
}

static bool admit_drop(OpeningRuntime *s,unsigned index)
{
    if (index<1 || index>=OPENING_FOE_LIMIT || s->foe[index].active)
        return fail(s,"duplicate or invalid drop actor");
    OpeningFoe *b=&s->foe[index];
    OpeningVec3 spawn=s->cfg.drop_origin[index-1];
    float floor_z;
    if (opening_terrain_floor(&s->cfg.terrain,s->cfg.bug_body,spawn.x,spawn.y,&floor_z)!=OPENING_GROUND_OK ||
        fabsf(floor_z-spawn.z)>1e-5f)
        return fail(s,"unverified Dropin_NoWait target floor");
    if (!marvel_dropin_start(&b->drop,s->cfg.drop_camera_height,spawn.z,
                             s->cfg.wall.gravity_z,-s->cfg.wall.gravity_max_speed) ||
        !marvel_bug_ko_init(&b->ko,s->cfg.ko))
        return fail(s,"drop actor refused authored activation");
    b->active=b->blocks=true;
    b->actor.hp=s->cfg.drop_hp[index-1];
    b->actor.face_left=s->cfg.drop_face_left[index-1];
    b->actor.p=(OpeningVec3){spawn.x,spawn.y,b->drop.z};
    b->actor.floor_z=floor_z;
    b->actor.accel.z=s->cfg.wall.gravity_z;
    b->actor.cap.z=s->cfg.wall.gravity_max_speed;
    animate(&b->actor,&s->cfg.drop_fall);
    return true;
}

/* Passive dialogue is not a camera/player lock or wave blocker. Events
 * indicate the two authored cues; this headless driver emits no audio. */
static void dialogue_pass(OpeningRuntime *s,uint32_t *events)
{
    if (!s->dialogue_active || s->dialogue_finished)
        return;
    if (!s->dialogue_started) {
        if (!s->audio_ready)
            return;
        s->dialogue_started=true;
        *events|=OPENING_PASSIVE_VO1;
    } else {
        s->dialogue_elapsed+=frame_seconds;
        if (s->dialogue_elapsed>=s->cfg.passive_voice_wait) {
            s->dialogue_finished=true;
            *events|=OPENING_PASSIVE_VO2;
        }
    }
}

static OpeningVec3 from_late(MarvelLateVec v){return (OpeningVec3){v.x,v.y,v.z};}
static MarvelLateVec to_late(OpeningVec3 v){return (MarvelLateVec){v.x,v.y,v.z};}

static MarvelLateBody late_sample(const OpeningFoe *b)
{
    const OpeningActor *a=&b->actor;
    return (MarvelLateBody){to_late(a->p),to_late(a->v),true,a->grounded,
                            b->late_clip,a->art.finished};
}

static bool apply_late(OpeningRuntime *s,OpeningFoe *b,MarvelLateCommand cmd)
{
    OpeningActor *a=&b->actor;
    if (cmd.events&MARVEL_LATE_PLAYFIELD_OFF)
        b->playfield_restored=false;
    if (cmd.write_position)
        a->p=from_late(cmd.position);
    if (cmd.write_motion) {
        a->v=from_late(cmd.velocity);
        a->accel=from_late(cmd.acceleration);
        a->cap=from_late(cmd.max_speed);
    }
    if (cmd.events&(MARVEL_LATE_DROP|MARVEL_LATE_JUMP))
        a->grounded=false;
    if (cmd.events&(MARVEL_LATE_FIRST_TOUCHDOWN|MARVEL_LATE_FINAL_TOUCHDOWN)) {
        if (!a->grounded || cmd.events&MARVEL_LATE_RESCUE)
            return fail(s,"late spawn requires actual floor contact");
        ++b->spawn_landings;
    }
    if (cmd.play_clip) {
        b->late_clip=cmd.clip;
        const OpeningClip *clip=&s->cfg.bug_idle;
        switch (cmd.clip) {
        case MARVEL_LATE_CLIP_UP:clip=&s->cfg.wall_clips[MARVEL_WALL_CLIP_JUMP_UP];break;
        case MARVEL_LATE_CLIP_APEX:clip=&s->cfg.wall_clips[MARVEL_WALL_CLIP_JUMP_APEX];break;
        case MARVEL_LATE_CLIP_DOWN:clip=&s->cfg.drop_fall;break;
        case MARVEL_LATE_CLIP_LAND:clip=&s->cfg.drop_land;break;
        default:break;
        }
        animate(a,clip);
    }
    if (cmd.events&MARVEL_LATE_PLAYFIELD_RESTORE) {
        float z;
        if (!a->grounded || opening_terrain_floor(&s->cfg.terrain,s->cfg.bug_body,a->p.x,a->p.y,&z)!=OPENING_GROUND_OK ||
            fabsf(a->p.z-z)>1e-5f)
            return fail(s,"late spawn restore requires known flat support");
        b->playfield_restored=true;
    }
    return true;
}

static bool admit_late(OpeningRuntime *s,unsigned index)
{
    if (index<3 || index>=OPENING_FOE_LIMIT || s->foe[index].active)
        return fail(s,"invalid late wave member admission");
    const unsigned i=index-3;
    OpeningFoe *b=&s->foe[index];
    OpeningActor *a=&b->actor;
    a->p=s->cfg.late_origin[i];
    a->hp=s->cfg.late_hp[i];
    a->face_left=s->cfg.late_face_left[i];
    a->accel.z=s->cfg.late_cfg[i].gravity_z;
    a->cap.z=s->cfg.late_cfg[i].gravity_max_speed;
    b->active=b->blocks=true;
    if (!marvel_late_spawn_init(&b->late,&s->cfg.late_cfg[i]) ||
        !marvel_bug_ko_init(&b->ko,s->cfg.ko))
        return fail(s,"late actor settings rejected");
    if (!apply_late(s,b,marvel_late_spawn_prepare(&b->late)))
        return false;
    const MarvelLateCommand launch=marvel_late_spawn_start(&b->late,late_sample(b),!a->face_left);
    if (!(launch.events&(MARVEL_LATE_DROP|MARVEL_LATE_JUMP)))
        return fail(s,"authored late event produced no launch");
    return apply_late(s,b,launch);
}

/* Runs at the start of the controlled local scene tick. The first block
 * cannot be acquired during takeover. Only its normal row 2 issues #36. */
static bool camera_wave_pass(OpeningRuntime *s,uint32_t *events)
{
    if (!s->intro_over || s->camera_released)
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
        s->foe[0].active=true;
        s->foe[0].blocks=true;
        uint32_t event=marvel_wall_bug_camera_wave_start(&s->foe[0].wall);
        if (!(event&MARVEL_WALL_EVENT_LAUNCH))
            return fail(s,"camera-owned wall trigger failed");
        sync_wall(s,event);
        *events|=OPENING_ISSUED_WALL_TRIGGER;
    } else if (s->row==OPENING_ROW_WALL_BUG && !s->foe[0].blocks) {
        if (!s->foe[0].ko_grounded || !s->foe[0].ko_bounced)
            return fail(s,"wall row cannot clear without completed grounded KO");
        s->row=OPENING_ROW_TROUBLE;
        s->row_timer=0;
        s->dialogue_active=s->cfg.continue_after_wall;
        *events|=OPENING_WAVE_CLEARED_BY_KO;
    } else if (s->row==OPENING_ROW_TROUBLE && s->cfg.continue_after_wall) {
        /* Row 3 is expressly nonblocking. Start row 4 even if the passive
         * line has not started, while retaining its own independent clock. */
        if (!admit_drop(s,1))
            return false;
        s->row=OPENING_ROW_FIRST_DROP;
        s->row_timer=s->cfg.row4_timeout;
        *events|=OPENING_ISSUED_FIRST_DROP;
    } else if (s->row==OPENING_ROW_FIRST_DROP && (wave_blockers(s)==0 || s->row_timer<=0)) {
        const bool still_alive=wave_blockers(s)!=0;
        if (!admit_drop(s,2))
            return false;
        s->row=OPENING_ROW_SECOND_DROP; /* solo excludes alternate index 5 */
        s->row_timer=s->cfg.row6_timeout;
        *events|=OPENING_ISSUED_SECOND_DROP;
        if (still_alive)
            *events|=OPENING_ADVANCED_ON_TIMEOUT;
    } else if (s->cfg.continue_until_unlock && s->row==OPENING_ROW_SECOND_DROP &&
               (wave_blockers(s)==0 || s->row_timer<=0)) {
        const bool still_alive=wave_blockers(s)!=0;
        if (!admit_late(s,3))
            return false;
        s->row=OPENING_ROW_BOUNCE;
        s->row_timer=0;
        *events|=OPENING_ISSUED_BOUNCE;
        if (still_alive) *events|=OPENING_ADVANCED_ON_TIMEOUT;
    } else if (s->cfg.continue_until_unlock && s->row==OPENING_ROW_BOUNCE && wave_blockers(s)==0) {
        if (!admit_late(s,4))
            return false;
        s->row=OPENING_ROW_FIRST_HOP;
        s->row_timer=s->cfg.row12_timeout;
        *events|=OPENING_ISSUED_FIRST_HOP;
    } else if (s->cfg.continue_until_unlock && s->row==OPENING_ROW_FIRST_HOP &&
               (wave_blockers(s)==0 || s->row_timer<=0)) {
        const bool still_alive=wave_blockers(s)!=0;
        if (!admit_late(s,5))
            return false;
        s->row=OPENING_ROW_FINAL_HOP;
        s->row_timer=0;
        *events|=OPENING_ISSUED_FINAL_HOP;
        if (still_alive) *events|=OPENING_ADVANCED_ON_TIMEOUT;
    } else if (s->cfg.continue_until_unlock && s->row==OPENING_ROW_FINAL_HOP && wave_blockers(s)==0) {
        s->row=OPENING_ROW_DONE; /* exhausted wave cursor, not camera release */
        s->block_done=true;
        *events|=OPENING_BLOCK_DONE;
    } else if (s->block_done && s->camera_owned && !s->cfg.camera_never_unlock) {
        /* Bounded fixture runs the separate camera observation on this
         * following update. Retail layer ordering can vary. */
        s->camera_owned=false;
        s->camera_released=true;
        *events|=OPENING_CAMERA_RELEASED;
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
        s->failed_contact=p;
        s->failed_actor=a==&s->hero ? 1u : 0u;
        for (unsigned i=0;i<OPENING_FOE_LIMIT;++i)
            if (a==&s->foe[i].actor) s->failed_actor=s->foe[i].identity;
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
    if ((a->attack_id&0xffffffu)==0xffffffu)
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

static bool sync_ko(OpeningRuntime *s,OpeningFoe *b,MarvelBugKoReply r)
{
    OpeningActor *a=&b->actor;
    if (r.events&MARVEL_BUG_KO_FALL_WATCHDOG)
        return fail(s,"fall watchdog is not a grounded KO proof");
    if (r.events&MARVEL_BUG_KO_BOUNCED) {
        if (!a->grounded || a->p.z!=a->floor_z)
            return fail(s,"KO bounced without verified floor contact");
        b->ko_bounced=true;
    }
    if (r.events&MARVEL_BUG_KO_ENTER_DOWN) {
        if (!b->ko_bounced || !a->grounded || a->p.z!=a->floor_z)
            return fail(s,"KO Down requires completed verified landing");
        b->ko_grounded=true;
    }
    if (r.events&MARVEL_BUG_KO_RELEASE_RING)
        b->slot_held=false;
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
    if (r.events&MARVEL_BUG_KO_DESPAWN)
        b->active=false;
    if (r.events&MARVEL_BUG_KO_WAVE_UNBLOCKED) {
        if (!b->ko_grounded)
            return fail(s,"unblock without grounded KO is not a clear");
        b->blocks=false;
    }
    return true;
}

static double block_draw(void *opaque,enum MarvelBlockDrawSite site)
{
    const OpeningRuntime *s=opaque;
    return site==MARVEL_BLOCK_DRAW_REACTIVE?s->cfg.reactive_guard_draw:1;
}

/* Stock reactive admission runs on an actual committed player attack, not
 * on seeing the strike collide. This test pins that draw site only. */
static void notify_player_attack(OpeningRuntime *s)
{
    if (!s->cfg.enable_reactive_guard)
        return;
    for (unsigned i=0;i<OPENING_FOE_LIMIT;++i) {
        OpeningFoe *b=&s->foe[i];
        OpeningActor *a=&b->actor;
        if (!b->active || !b->entered)
            continue;
        enum MarvelBlockMode mode=a->phase==ACT_IDLE ?
            (b->slot_held?MARVEL_BLOCK_SEEKING:MARVEL_BLOCK_IDLE):MARVEL_BLOCK_OTHER;
        if (marvel_bug_block_react(&b->guard_state,&s->cfg.guard,mode,b->has_target,
                                  true,true,true,a->p.x,a->p.y-a->p.z,s->hero.p.x,
                                  s->hero.p.y-s->hero.p.z,block_draw,s)) {
            a->phase=ACT_BLOCK;
            a->v.x=a->v.y=a->v.z=0;
            a->cap.x=a->cap.y=0;
            a->face_left=s->hero.p.x<a->p.x;
            animate(a,&s->cfg.bug_guard_clip);
        }
    }
}

static bool tick_bug(OpeningRuntime *s,OpeningFoe *b,bool frozen)
{
    OpeningActor *a=&b->actor;
    OpeningActor *hero=&s->hero;
    if (!b->entered)
        return true;
    if (a->phase==ACT_KO) {
        MarvelBugKoSample sample={a->p.z,a->floor_z,a->v.z,a->cap.z,a->grounded,
                                  frozen,false,b->ko.clip,a->art.finished};
        return sync_ko(s,b,marvel_bug_ko_tick(&b->ko,frame_seconds,sample));
    }
    if (a->phase==ACT_BLOCK) {
        if (marvel_bug_block_tick_hold(&b->guard_state,frame_seconds))
            set_idle(a,&s->cfg.bug_idle);
        return true;
    }
    if (frozen)
        return true;
    b->enemy_pick-=frame_seconds;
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
            b->enemy_cooldown=s->cfg.enemy_cooldown_after;
        } else {
            return true;
        }
    }
    b->has_target=hero->hp>0 && s->player_spawned;
    if (!b->has_target) {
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
    if (b->enemy_pick<=0 && !b->slot_held) {
        b->slot_held=true;
        b->enemy_pick=s->cfg.enemy_pick_delay;
    }
    if (b->slot_held && at_slot && in_range && a->grounded &&
        b->enemy_cooldown<=0) {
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
    if (is_bug) victim->face_left=attacker->p.x<victim->p.x;
    victim->freeze=fmaxf(s->cfg.freeze_hit,victim->freeze);
    attacker->freeze=fmaxf(s->cfg.freeze_hit,attacker->freeze);
    attacker->freeze_just_started=true;
    victim->hurt=is_bug?s->cfg.hurt_bug:s->cfg.hurt_hero;
    victim->v.x=victim->v.y=0;
    victim->push_x=dx*s->cfg.push_strength;
    victim->push_y=0;
    victim->pending_push=true;
    cap_planar(victim,0,0,0,s->cfg.push_decel);
    animate(victim,is_bug?&s->cfg.bug_hurt:&s->cfg.hero_hurt);
}

static bool attempt_attack(OpeningRuntime *s,OpeningFoe *b,bool bug_attack,OpeningWitness *w)
{
    OpeningActor *a=bug_attack?&b->actor:&s->hero;
    OpeningActor *v=bug_attack?&s->hero:&b->actor;
    if (!b->active || (bug_attack && !b->entered) || !s->player_has_control || a->hp<=0 || v->hp<=0 ||
        a->phase!=ACT_STRIKE || !a->art.clip || !v->art.clip ||
        a->art.finished || (a->freeze>0 && !a->freeze_just_started))
        return true;
    const OpeningBox offense=a->art.clip->attack[a->art.frame], hurt=v->art.clip->hurt[v->art.frame];
    MarvelCombatBox attacker=project_actor(a,offense,bug_attack?s->cfg.bug_strike_depth:s->cfg.hero_strike_depth,
                                          bug_attack?b->identity:1);
    MarvelCombatBox target=project_actor(v,hurt,bug_attack?s->cfg.hero_depth:s->cfg.bug_depth,
                                        bug_attack?1:b->identity);
    const bool body_contact=marvel_combat_overlap(attacker,target,true);
    int shield=-1;
    bool shield_contact=false;
    if (!bug_attack && v->phase==ACT_BLOCK) {
        const MarvelCombatBox guard=project_actor(v,s->cfg.bug_shield[v->art.frame],s->cfg.bug_depth,b->identity);
        shield_contact=marvel_combat_overlap(attacker,guard,true);
        if (shield_contact) {
            struct MarvelShieldContact contact={1,MARVEL_SHIELD_FRONT};
            shield=marvel_bug_block_choose_shield(&contact,1,a->p.x,!a->face_left,v->p.x,!v->face_left);
        }
    }
    if (!body_contact && !shield_contact)
        return true;
    if (!bug_attack && !b->entered)
        return fail(s,"authored pre-combat contact needs a real spawn reaction");
    const bool blocked=marvel_bug_block_succeeds(true,shield>=0,true,false,false,false,false,false,false);
    const int32_t before=v->hp;
    MarvelHitVictim hv={before,blocked,true,v->hit_ids,v->hit_count,64};
    int32_t damage=0;
    enum MarvelHitStatus res=marvel_accept_single_hit(&hv,a->attack_id,
                          bug_attack?s->cfg.bug_damage:s->cfg.authored.light_damage,&damage);
    if (res==MARVEL_HIT_INVALID)
        return fail(s,"single-hit bookkeeping refused candidate");
    v->hit_count=hv.used;
    v->hp=hv.hp;
    if (blocked && res!=MARVEL_HIT_DUPLICATE) {
        w->guarded_hit_mask|=1u<<(b->identity-2);
        a->freeze=fmaxf(a->freeze,s->cfg.freeze_hit);
        a->freeze_just_started=true;
        v->freeze=fmaxf(v->freeze,s->cfg.freeze_hit);
        v->v.x=(a->face_left?-1.f:1.f)*s->cfg.push_strength;
        v->v.y=0;
        cap_planar(v,0,0,0,s->cfg.push_decel);
    }
    if (damage<=0)
        return true;
    if (bug_attack) {
        w->player_hit=true;
        w->incoming_hit_mask|=1u<<(b->identity-2);
    } else {
        w->bug_hit=true;
        w->accepted_hit_mask|=1u<<(b->identity-2);
    }
    if (v->hp>0) {
        if (!bug_attack && v->phase==ACT_STRIKE)
            b->enemy_cooldown=s->cfg.enemy_cooldown_after;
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
    MarvelBugKoReply effect=marvel_bug_ko_confirm_hit(&b->ko,
          (MarvelBugKoHit){(unsigned)before,0,(unsigned)damage,nx,0,s->cfg.freeze_hit,true,true});
    if (!(effect.events&MARVEL_BUG_KO_LETHAL_ACCEPTED))
        return fail(s,"KO rejected confirmed lethal damage");
    v->face_left=!a->face_left;
    a->freeze=fmaxf(a->freeze,s->cfg.freeze_hit);
    a->freeze_just_started=true;
    return sync_ko(s,b,effect);
}

static enum OpeningPose actor_pose(const OpeningRuntime *s,const OpeningFoe *b)
{
    const OpeningActor *a=b?&b->actor:&s->hero;
    if (a->phase==ACT_STRIKE) return OPENING_POSE_ATTACK;
    if (a->phase==ACT_HURT) return OPENING_POSE_HURT;
    if (a->phase==ACT_BLOCK) return OPENING_POSE_BLOCK;
    if (!b) return a->phase==ACT_KO?OPENING_POSE_DOWN:OPENING_POSE_IDLE;
    if (a->phase==ACT_KO) {
        switch (b->ko.clip) {
        case MARVEL_BUG_KO_CLIP_ASCENDING:return OPENING_POSE_KO_ASCEND;
        case MARVEL_BUG_KO_CLIP_DESCENDING:return OPENING_POSE_KO_DESCEND;
        case MARVEL_BUG_KO_CLIP_BOUNCE:return OPENING_POSE_KO_BOUNCE;
        case MARVEL_BUG_KO_CLIP_DOWN:return OPENING_POSE_DOWN;
        default:return OPENING_POSE_IDLE;
        }
    }
    if (b->entered) return OPENING_POSE_IDLE;
    if (b->identity>=5) {
        switch (b->late_clip) {
        case MARVEL_LATE_CLIP_UP:return OPENING_POSE_JUMP_UP;
        case MARVEL_LATE_CLIP_APEX:return OPENING_POSE_JUMP_APEX;
        case MARVEL_LATE_CLIP_DOWN:return OPENING_POSE_JUMP_DOWN;
        case MARVEL_LATE_CLIP_LAND:return OPENING_POSE_LAND;
        default:return OPENING_POSE_IDLE;
        }
    }
    if (b->identity!=2) {
        switch (b->drop.phase) {
        case MARVEL_DROP_FALL:return OPENING_POSE_JUMP_DOWN;
        case MARVEL_DROP_LAND:return OPENING_POSE_LAND;
        default:return OPENING_POSE_IDLE;
        }
    }
    switch (b->wall.clip) {
    case MARVEL_WALL_CLIP_SPAWN_WALL:return OPENING_POSE_WALL_SPAWN;
    case MARVEL_WALL_CLIP_FALL:return OPENING_POSE_WALL_FALL;
    case MARVEL_WALL_CLIP_JUMP_UP:return OPENING_POSE_JUMP_UP;
    case MARVEL_WALL_CLIP_JUMP_APEX:return OPENING_POSE_JUMP_APEX;
    case MARVEL_WALL_CLIP_JUMP_DOWN:return OPENING_POSE_JUMP_DOWN;
    case MARVEL_WALL_CLIP_LAND:return OPENING_POSE_LAND;
    default:return OPENING_POSE_IDLE;
    }
}

static void advance_spawn(OpeningRuntime *s,OpeningFoe *b,uint32_t *events)
{
    OpeningActor *a=&b->actor;
    if (!b->active || b->entered)
        return;
    if (b->identity==2) {
        if (b->wall.phase==MARVEL_WALL_BUG_AIRBORNE) {
            uint32_t step=marvel_wall_bug_after_collision(&b->wall,
                (MarvelWallBugPhysicsSample){to_wall(a->p),to_wall(a->v),true,a->grounded,a->art.finished});
            sync_wall(s,step);
        } else if (b->wall.phase==MARVEL_WALL_BUG_LANDING) {
            uint32_t finish=marvel_wall_bug_land_tick(&b->wall,a->art.finished);
            sync_wall(s,finish);
            if (finish&MARVEL_WALL_EVENT_ENTER_COMBAT) {
                b->entered=true;
                *events|=OPENING_COMBAT_ENTERED;
            }
        }
    } else if (b->identity>=5) {
        if (!apply_late(s,b,marvel_late_spawn_outer_tick(&b->late,!a->face_left))) return;
        if (!apply_late(s,b,marvel_late_spawn_nested_tick(&b->late,late_sample(b)))) return;
        MarvelLateCommand enter=marvel_late_spawn_enter_combat(&b->late,b->active,true,true,b->playfield_restored);
        if (enter.events&MARVEL_LATE_ENTER_COMBAT)
            b->entered=true;
    } else {
        enum MarvelDropPhase prior=b->drop.phase;
        b->drop.z=a->p.z;
        b->drop.vz=a->v.z;
        bool entered=marvel_dropin_update(&b->drop,true,a->grounded,true,a->art.finished);
        if (prior==MARVEL_DROP_FALL && b->drop.phase==MARVEL_DROP_LAND) {
            a->v.x=a->v.y=a->v.z=0;
            animate(a,&s->cfg.drop_land);
        }
        if (entered) {
            b->entered=true;
            *events|=b->identity==3?OPENING_FIRST_DROP_ENTERED:OPENING_SECOND_DROP_ENTERED;
        }
    }
    if (b->entered) {
        b->enemy_cooldown=s->cfg.enemy_cooldown_first;
        b->enemy_pick=0;
        set_idle(a,&s->cfg.bug_idle);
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
    dialogue_pass(s,&w->transitions);
    if (!camera_wave_pass(s,&w->transitions))
        return false;

    const bool hero_frozen=s->hero.freeze>0;
    s->hero.freeze_just_started=false;
    if (!hero_frozen)
        advance_art(&s->hero,s->hero.phase==ACT_IDLE);
    const uint32_t prior_attack=s->hero.attack_id;
    sample_hero(s,in,hero_frozen);
    if (s->hero.attack_id!=prior_attack) notify_player_attack(s);
    if (s->error)
        return false;
    for (unsigned i=0;i<OPENING_FOE_LIMIT;++i) {
        OpeningFoe *b=&s->foe[i];
        OpeningActor *a=&b->actor;
        if (!b->active && i!=0)
            continue;
        bool frozen=a->freeze>0;
        a->freeze_just_started=false;
        if (!frozen) {
            const bool loop=a->phase==ACT_IDLE &&
                (b->entered || (i==0 && b->wall.phase==MARVEL_WALL_BUG_WAIT_CAMERA));
            advance_art(a,loop);
        }
        bool prior_ko=b->ko_grounded;
        if (!tick_bug(s,b,frozen))
            return false;
        if (i==0 && b->ko_grounded && !prior_ko)
            w->transitions|=OPENING_GROUNDED_KO;
        b->enemy_cooldown-=frame_seconds;
        if (b->entered) marvel_bug_block_after_fsm(&b->guard_state,a->phase==ACT_KO,frame_seconds);
        if (frozen)
            a->freeze=fmaxf(0,a->freeze-frame_seconds);
        advance_spawn(s,b,&w->transitions);
        if (s->error) return false;
    }

    /* Art/state first, freezable clocks then physics then live hitboxes.
     * A new freeze created by the later collision pass keeps its full time. */
    if (hero_frozen) s->hero.freeze=fmaxf(0,s->hero.freeze-frame_seconds);
    if (s->player_has_control && s->hero.phase!=ACT_KO && s->hero.freeze<=0 &&
        !body_step(s,&s->hero,s->cfg.hero_body,true,false))
        return false;
    for (unsigned i=0;i<OPENING_FOE_LIMIT;++i) {
        OpeningFoe *b=&s->foe[i];
        if (!b->active)
            continue;
        bool wall_air=i==0 && b->wall.phase==MARVEL_WALL_BUG_AIRBORNE;
        bool drop_air=(i==1 || i==2) && b->drop.phase==MARVEL_DROP_FALL;
        bool late_air=i>=3 && (b->late.phase==MARVEL_LATE_DROP_FALL || b->late.phase==MARVEL_LATE_JUMP_FALL);
        if (wall_air || drop_air || late_air ||
            (b->entered && b->actor.freeze<=0 && marvel_bug_ko_body_active(&b->ko))) {
            if (!body_step(s,&b->actor,s->cfg.bug_body,b->entered,wall_air||drop_air||late_air))
                return false;
        }
    }
    for (unsigned order=0;order<2;++order) {
        bool enemy=order==0?s->cfg.enemy_first_in_tie:!s->cfg.enemy_first_in_tie;
        for (unsigned i=0;i<OPENING_FOE_LIMIT;++i)
            if (s->foe[i].active && !attempt_attack(s,&s->foe[i],enemy,w))
                return false;
    }

    const OpeningFoe *first=&s->foe[0];
    w->tick=s->tick;
    w->row=s->row;
    w->camera_block_owned=s->camera_owned && s->camera_permitted;
    w->camera_released=s->camera_released;
    w->player_has_control=s->player_has_control && s->hero.phase==ACT_IDLE && s->hero.freeze<=0;
    w->bug_is_blocking=first->blocks;
    w->bug_grounded=first->actor.grounded;
    w->landed=first->wall.phase>=MARVEL_WALL_BUG_LANDING;
    w->hit_frozen=s->hero.freeze>0 || first->actor.freeze>0;
    w->bug_ko=first->actor.phase==ACT_KO;
    w->wave_remaining=fmaxf(0,s->row_timer);
    w->player_hp=(uint16_t)s->hero.hp;
    w->bug_hp=(uint16_t)first->actor.hp;
    w->blocker_count=(uint8_t)wave_blockers(s);
    w->ko_grounded=first->ko_grounded;
    w->ko_bounced=first->ko_bounced;
    w->hero_spawned=s->player_spawned;
    w->bug_visible=first->ko.visible && marvel_bug_ko_body_active(&first->ko);
    w->hero_face_left=s->hero.face_left;
    w->bug_face_left=first->actor.face_left;
    w->hero_pose=actor_pose(s,NULL);
    w->bug_pose=actor_pose(s,first);
    w->hero_attacking=s->hero.phase==ACT_STRIKE;
    w->bug_attacking=first->actor.phase==ACT_STRIKE;
    w->hero_attack_frame=(uint8_t)s->hero.art.frame;
    w->bug_attack_frame=(uint8_t)first->actor.art.frame;
    w->hero=s->hero.p;
    w->bug=first->actor.p;
    w->passive_started=s->dialogue_started;
    w->passive_done=s->dialogue_finished;
    for (unsigned i=0;i<OPENING_FOE_LIMIT;++i) {
        const OpeningFoe *b=&s->foe[i];
        const OpeningActor *a=&b->actor;
        w->foes[i]=(OpeningFoeWitness){
            .identity=b->identity,.position=a->p,.frame=(unsigned)a->art.frame,.spawn_landings=b->spawn_landings,
            .pose=actor_pose(s,b),.hp=(uint16_t)a->hp,.active=b->active,
            .visible=(b->active || (i==0 && b->wall.phase==MARVEL_WALL_BUG_WAIT_CAMERA)) && b->ko.visible,
            .blocks=b->blocks,.grounded=a->grounded,
            .entered=b->entered,.ko_down=b->ko_grounded,.face_left=a->face_left,
            .playfield_restored=b->playfield_restored
        };
    }
    return true;
}
