#ifndef MARVEL_NATIVE_BUG_KO_H
#define MARVEL_NATIVE_BUG_KO_H
#include "solo_body_contact.h"

typedef enum MarvelNativeBugState {
    MARVEL_NATIVE_BUG_LIVE=0,MARVEL_NATIVE_BUG_KNOCKDOWN=13,
    MARVEL_NATIVE_BUG_DOWN=15,MARVEL_NATIVE_BUG_CLEANUP_FALL=16,
    MARVEL_NATIVE_BUG_INACTIVE=100
} MarvelNativeBugState;

typedef enum MarvelNativeBugClip {
    MARVEL_NATIVE_KO_OTHER,MARVEL_NATIVE_KO_ASCEND,MARVEL_NATIVE_KO_DESCEND,
    MARVEL_NATIVE_KO_BOUNCE,MARVEL_NATIVE_KO_DOWN
} MarvelNativeBugClip;

typedef enum MarvelNativeBugEvent {
    MARVEL_NATIVE_KO_INTERRUPT_OFFENSE,MARVEL_NATIVE_KO_FREEZE,
    MARVEL_NATIVE_KO_BEGIN_PREDEATH,MARVEL_NATIVE_KO_END_PREDEATH,MARVEL_NATIVE_KO_CLEAR_FLYING,
    MARVEL_NATIVE_KO_DEFER_RING_RELEASE,MARVEL_NATIVE_KO_CAMERA_WAVE_FLAG,
    MARVEL_NATIVE_KO_KO_MESSAGE,MARVEL_NATIVE_KO_DIE,MARVEL_NATIVE_KO_START_DEATH,
    MARVEL_NATIVE_KO_DEATH_FX,MARVEL_NATIVE_KO_DROP_PICKUP,
    MARVEL_NATIVE_KO_CLEAR_OVERRIDE_DECEL,MARVEL_NATIVE_KO_RESET_MOTION_FACTOR,
    MARVEL_NATIVE_KO_ANIM,MARVEL_NATIVE_KO_AUDIO_BOUNCE,
    MARVEL_NATIVE_KO_CHECK_MIRROR_PUSHBACK,MARVEL_NATIVE_KO_STOP_ANIM,
    MARVEL_NATIVE_KO_VISIBLE,MARVEL_NATIVE_KO_STOP_BODY_ATTACK,
    MARVEL_NATIVE_KO_DISABLE_DAMAGE,MARVEL_NATIVE_KO_DESPAWN,
    MARVEL_NATIVE_KO_WATCHDOG_DESPAWN
} MarvelNativeBugEvent;

typedef struct MarvelNativeBugImpulse { float speed,deceleration; } MarvelNativeBugImpulse;
typedef struct MarvelNativeBugKOConfig {
    MarvelNativeBugImpulse launch_x,launch_z,ground_bounce_x,ground_bounce_z;
    float gravity_acceleration,gravity_cap,impulse_scale,cleanup_fall_impulse;
    float flying_delay_min,flying_delay_max,blink_interval,blink_duration;
    /* Source/data affirmative guards; alternate archetypes are unsupported. */
    bool on_ko_knockdown,can_bounce,can_camera_collide,despawn_on_death;
    bool predeath_fx,death_explosion,grants_kd_invulnerability;
} MarvelNativeBugKOConfig;

typedef struct MarvelNativeBugKOServices {
    void *ctx;
    /* Effects on the actual actor/world, in source order. Anim, visible and
     * active-in-wave events carry their enum/boolean in value. FREEZE carries seconds.
     * Defer marks the existing Enemy.Tick ring path, not an immediate release. */
    void (*event)(void *ctx,MarvelNativeBugEvent code,int value,float seconds);
    /* Global ParisMath random stream, not a per-enemy RNG. Must advance at each
     * genuine state13 exit, even when the authored endpoints coincide. */
    double (*global_draw)(void *ctx);
} MarvelNativeBugKOServices;

typedef struct MarvelNativeBugKOHit {
    unsigned hp_before,hp_after,damage_done,result_kind;
    bool accepted,authority,is_fresh_ordinary_damage,victim_just_died,has_direction;
    float normal_x,normal_y,freeze_seconds;
    /* Per-result fields, not fallback launch data. Ordinary fresh result has
     * factor 0; overrides are empty. */
    float damage_bounce_factor;
    MarvelNativeBugImpulse override_bounce_x,override_bounce_z;
    bool has_bounce_override_x,has_bounce_override_z;
} MarvelNativeBugKOHit;

typedef struct MarvelNativeBugKOFrame {
    MarvelNativeBugClip clip;
    bool clip_finished,frozen,reaction_paused,visible_on_screen;
    bool active_burn,death_fx_active,instigator_can_mirror_pushback;
    int horizontal_value; /* engine facing sign after StartKnockdownHit adjust */
} MarvelNativeBugKOFrame;

typedef struct MarvelNativeBugKO {
    MarvelNativeBugKOConfig cfg;
    MarvelNativeBugKOServices svc;
    MarvelNativeBugKOHit hit;
    MarvelNativeBugState state;
    float timer,flying_recover_delay;
    bool active_in_wave,dead,waiting_collision,reaction_started,bounced,finished_large_bounce;
    bool started_blink,saved_camera,saved_camera_valid,mirror_pending,mirror_wait;
} MarvelNativeBugKO;

bool marvel_native_bug_ko_init(MarvelNativeBugKO *,MarvelNativeBugKOConfig,
                               MarvelNativeBugKOServices,bool initial_wave_flag);
/* Owned accepted ordinary hit, result2, previously alive. No synthetic kill. */
bool marvel_native_bug_ko_hit(MarvelNativeBugKO *,MarvelSoloBody *,MarvelNativeBugKOHit);
/* Separate Boss.CleanupSpawnedObjects caller; not called for an ordinary opener. */
bool marvel_native_bug_ko_cleanup_fall(MarvelNativeBugKO *,MarvelSoloBody *);
/* Tick before body, then PostTick after CollisionManager and attack phase. */
bool marvel_native_bug_ko_tick(MarvelNativeBugKO *,MarvelSoloBody *,float dt,MarvelNativeBugKOFrame);
bool marvel_native_bug_ko_post_tick(MarvelNativeBugKO *,MarvelSoloBody *);
/* Uses actual object Active; incorporated spawner receipt is false for the
 * authored unlinked opener Bugs. No lease derived merely from HP or animation. */
bool marvel_native_bug_ko_counts_for_wave(const MarvelNativeBugKO *,bool actor_active,bool spawner_blocks);

#endif
