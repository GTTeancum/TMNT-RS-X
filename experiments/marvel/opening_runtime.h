#ifndef MARVEL_OPENING_RUNTIME_H
#define MARVEL_OPENING_RUNTIME_H
#include <stddef.h>
#include "opening_scene.h"
#include "opening_terrain.h"
#include "wall_bug_spawn.h"
#include "bug_ko.h"

enum { OPENING_CLIP_LIMIT=64 };
typedef struct OpeningBox { int16_t x,y,w,h; } OpeningBox;
typedef struct OpeningClip {
    unsigned count;
    float duration[OPENING_CLIP_LIMIT];
    OpeningBox hurt[OPENING_CLIP_LIMIT], attack[OPENING_CLIP_LIMIT];
} OpeningClip;

/* The first integrated headless path selects one admissible neutral solo
 * attack branch with supplied replay RNG outcomes, not retail RNG parity.
 * No asset pixels or serialized game objects are built into these structs. */
typedef struct OpeningRuntimeConfig {
    OpeningAuthored authored;
    MarvelWallBugConfig wall;
    MarvelBugKoConfig ko;
    OpeningTerrain terrain;
    OpeningCameraRect combat_camera;
    OpeningBody hero_body, bug_body;
    OpeningClip hero_idle, hero_light, hero_hurt;
    OpeningClip bug_idle, bug_light, bug_hurt;
    OpeningClip wall_clips[7], ko_clips[5];
    float hero_depth, bug_depth, hero_strike_depth, bug_strike_depth;
    float bug_speed, bug_accel, bug_damage, enemy_pick_delay;
    float enemy_cooldown_first, enemy_cooldown_after, enemy_reach, player_reach;
    float hero_buffer_seconds, hurt_hero, hurt_bug, freeze_hit;
    float push_strength, push_decel;
    float intro_row_delay;
    bool enemy_first_in_tie;
} OpeningRuntimeConfig;

typedef struct OpeningRuntime OpeningRuntime;
OpeningRuntime *opening_runtime_create(const OpeningRuntimeConfig *cfg);
void opening_runtime_destroy(OpeningRuntime *s);
/* External ownership gate: wrong camera can let a timer tick, but cannot advance. */
void opening_runtime_allow_camera(OpeningRuntime *s, bool permit);

/* Host integration tests tick at 60 Hz. The runtime advances the intro,
 * matching camera admission, actor states and body/attack passes together. */
bool opening_runtime_tick(OpeningRuntime *s, OpeningInput in,
                          bool intro_ready, OpeningWitness *out);
const char *opening_runtime_error(const OpeningRuntime *s);
#endif
