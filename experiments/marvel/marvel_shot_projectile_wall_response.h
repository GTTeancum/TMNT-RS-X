#ifndef MARVEL_SHOT_PROJECTILE_WALL_RESPONSE_H
#define MARVEL_SHOT_PROJECTILE_WALL_RESPONSE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t asset_identity;
    uint64_t live_actor_generation;
    int32_t bounce_counter, bounce_total; /* read after actual sound callback */
    bool prefix_verified; /* exact caller, marker/sound gates + genuine has_hit_ground */
    bool fixed_normal_base_shot;
    bool has_hit_ground;
    bool die_on_hit_wall, can_die_before_arming;
    float arming_delay_timer;
} MarvelShotWallLive;

typedef enum {
    MARVEL_SHOT_WALL_UNBOUND = 0, /* do not run legacy death */
    MARVEL_SHOT_WALL_KEEP,
    MARVEL_SHOT_WALL_AUTHORITY_NOOP,
    MARVEL_SHOT_WALL_KILLED,
    MARVEL_SHOT_WALL_GROUND_STOP,
    MARVEL_SHOT_WALL_GROUND_PLAY
} MarvelShotWallResult;

typedef enum {
    MARVEL_SHOT_GROUND_CLIP_UNVERIFIED = 0,
    MARVEL_SHOT_GROUND_CLIP_PROVEN_INVALID, /* actual null/empty or typed IsValid false */
    MARVEL_SHOT_GROUND_CLIP_VALID
} MarvelShotGroundClipStatus;

typedef enum {
    MARVEL_SHOT_WALL_REQUIRE_AUTHORITY_READ = 1,
    MARVEL_SHOT_WALL_REQUIRE_GROUND_RESET_PLAY
} MarvelShotWallOwnerRequirement;

typedef struct {
    /* Bound actor callbacks must be real owner methods; authorize is a read-only
     * capability check, not an early call to IsValid/Play or an alternate FSM. */
    bool (*authorize)(void *, const MarvelShotWallLive *, MarvelShotWallOwnerRequirement);
    bool (*read_authority)(void *, bool *); /* true return means checked */
    bool (*change_dead_from_base_kill)(void *); /* only for proven authority */
    bool (*reset_live_displacement)(void *); /* actual/fully equivalent ResetSpeed */
    MarvelShotGroundClipStatus (*read_typed_ground_clip)(void *, uint32_t *trusted_clip_key);
    bool (*play_ground_keep_false_speed_one)(void *, uint32_t trusted_clip_key);
} MarvelShotWallOps;

static inline MarvelShotWallResult marvel_shot_no_bounce_wall(
    const MarvelShotWallLive *w, const MarvelShotWallOps *ops, void *live_owner)
{
    if (!w || !ops || !live_owner || !w->asset_identity || !w->live_actor_generation ||
        !w->prefix_verified || !w->fixed_normal_base_shot ||
        w->bounce_counter < w->bounce_total)
        return MARVEL_SHOT_WALL_UNBOUND;

    if (w->die_on_hit_wall &&
        (w->can_die_before_arming || w->arming_delay_timer <= 0.0f)) {
        bool authority;
        if (!ops->authorize || !ops->read_authority ||
            !ops->authorize(live_owner, w, MARVEL_SHOT_WALL_REQUIRE_AUTHORITY_READ) ||
            !ops->read_authority(live_owner, &authority))
            return MARVEL_SHOT_WALL_UNBOUND;
        if (!authority) return MARVEL_SHOT_WALL_AUTHORITY_NOOP; /* false: no network */
        return ops->change_dead_from_base_kill &&
            ops->change_dead_from_base_kill(live_owner) ?
            MARVEL_SHOT_WALL_KILLED : MARVEL_SHOT_WALL_UNBOUND;
    }

    if (!w->has_hit_ground) return MARVEL_SHOT_WALL_KEEP;
    if (!ops->authorize || !ops->reset_live_displacement ||
        !ops->read_typed_ground_clip || !ops->play_ground_keep_false_speed_one ||
        !ops->authorize(live_owner, w, MARVEL_SHOT_WALL_REQUIRE_GROUND_RESET_PLAY) ||
        !ops->reset_live_displacement(live_owner))
        return MARVEL_SHOT_WALL_UNBOUND;

    uint32_t clip_key;
    switch (ops->read_typed_ground_clip(live_owner, &clip_key)) {
    case MARVEL_SHOT_GROUND_CLIP_PROVEN_INVALID: return MARVEL_SHOT_WALL_GROUND_STOP;
    case MARVEL_SHOT_GROUND_CLIP_VALID:
        return ops->play_ground_keep_false_speed_one(live_owner, clip_key) ?
            MARVEL_SHOT_WALL_GROUND_PLAY : MARVEL_SHOT_WALL_UNBOUND;
    default: return MARVEL_SHOT_WALL_UNBOUND;
    }
}
#endif
