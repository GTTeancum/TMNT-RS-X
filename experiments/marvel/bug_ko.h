#ifndef MARVEL_BUG_KO_H
#define MARVEL_BUG_KO_H

#include <stdbool.h>
#include <stdint.h>

/* Ordinary authoritative Stage01 melee death. The scene owns the body,
 * damage, freeze clock, ring, animator, and camera wave iteration. */
typedef enum MarvelBugKoPhase {
    MARVEL_BUG_KO_LIVE,
    MARVEL_BUG_KO_FALL,
    MARVEL_BUG_KO_DOWN,
    MARVEL_BUG_KO_INACTIVE
} MarvelBugKoPhase;

typedef enum MarvelBugKoClip {
    MARVEL_BUG_KO_CLIP_NONE,
    MARVEL_BUG_KO_CLIP_ASCENDING,
    MARVEL_BUG_KO_CLIP_DESCENDING,
    MARVEL_BUG_KO_CLIP_BOUNCE,
    MARVEL_BUG_KO_CLIP_DOWN
} MarvelBugKoClip;

enum MarvelBugKoEvent {
    MARVEL_BUG_KO_LETHAL_ACCEPTED = 1u << 0,
    MARVEL_BUG_KO_RELEASE_RING    = 1u << 1,
    MARVEL_BUG_KO_MOTION          = 1u << 2,
    MARVEL_BUG_KO_PLAY_CLIP       = 1u << 3,
    MARVEL_BUG_KO_WAVE_UNBLOCKED  = 1u << 4,
    MARVEL_BUG_KO_ENTER_DOWN      = 1u << 5,
    MARVEL_BUG_KO_BEGIN_BLINK     = 1u << 6,
    MARVEL_BUG_KO_VISIBILITY      = 1u << 7,
    MARVEL_BUG_KO_DESPAWN         = 1u << 8,
    MARVEL_BUG_KO_FALL_WATCHDOG    = 1u << 9,
    MARVEL_BUG_KO_BOUNCED         = 1u << 10
};

typedef struct MarvelBugKoVec { float x, y, z; } MarvelBugKoVec;

typedef struct MarvelBugKoConfig {
    float horizontal_launch, horizontal_deceleration, vertical_launch;
    float gravity_acceleration, gravity_max_speed, bounce_deceleration;
    float fall_watchdog, blink_duration, blink_interval;
    bool knockdown_on_ko, allow_bounce;
} MarvelBugKoConfig;

typedef struct MarvelBugKoHit {
    unsigned hp_before, hp_after, damage_done;
    float direction_x, direction_y; /* Resolved unit planar hit normal. */
    float freeze_duration; /* Resolved from the accepted hit. */
    bool accepted, authority;
} MarvelBugKoHit;

typedef struct MarvelBugKoSample {
    float world_z, floor_z, velocity_z, target_velocity_z;
    bool grounded; /* IsOnGround-equivalent from the body, not world_z == 0. */
    bool frozen, reaction_paused;
    MarvelBugKoClip animator_clip;
    bool animator_finished;
} MarvelBugKoSample;

typedef struct MarvelBugKoReply {
    uint32_t events;
    MarvelBugKoClip clip; /* PLAY_CLIP: choose this actor's authored animation. */
    MarvelBugKoVec velocity, acceleration, target_velocity; /* MOTION: apply now. */
    float freeze_duration; /* LETHAL_ACCEPTED: start freeze if eligible. */
    bool visible; /* VISIBILITY: apply this value; otherwise informative. */
} MarvelBugKoReply;

typedef struct MarvelBugKo {
    MarvelBugKoConfig config;
    MarvelBugKoPhase phase;
    MarvelBugKoClip clip;
    float direction_x, direction_y, fall_remaining, blink_elapsed;
    bool wave_lease, visible, ring_release_pending;
    bool reaction_started, waiting_collision, bounced, blinking;
} MarvelBugKo;

/* Init once for a live contributing actor, after normal spawn setup. */
bool marvel_bug_ko_init(MarvelBugKo *bug, MarvelBugKoConfig config);
/* Call only with a completed HP-changing ordinary result, never a button press
 * or geometry candidate. Rejected/duplicate calls cause no state changes. */
MarvelBugKoReply marvel_bug_ko_confirm_hit(MarvelBugKo *bug, MarvelBugKoHit hit);
/* Tick in enemy-state phase, before current world physics. Feed previously
 * resolved body contact and current animator status for this actor. Apply
 * RELEASE_RING before MOTION/clip callbacks. No timestep advances in confirm. */
MarvelBugKoReply marvel_bug_ko_tick(MarvelBugKo *bug, float dt, MarvelBugKoSample sample);
bool marvel_bug_ko_blocks_wave(const MarvelBugKo *bug);
bool marvel_bug_ko_body_active(const MarvelBugKo *bug);

#endif
