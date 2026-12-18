/* Controlled Dropin_NoWait downstream of an explicit trigger.
 * No camera-wave activation, movable floor, client attacks or animation
 * playback is implied. The caller supplies each grounded/clip-finished event.
 */
#include <stdbool.h>
#include <math.h>

enum MarvelDropPhase { MARVEL_DROP_FALL, MARVEL_DROP_LAND, MARVEL_DROP_IDLE, MARVEL_DROP_COMBAT };
typedef struct MarvelDropIn {
    float z, vz, floor, acceleration, terminal_speed;
    enum MarvelDropPhase phase;
    bool collision_update_seen;
} MarvelDropIn;

bool marvel_dropin_start(MarvelDropIn *s, float logical_height, float floor,
        float acceleration, float terminal_speed)
{
    float start_z = logical_height+20.0f;
    if (!s || !isfinite(start_z) || !isfinite(floor) || start_z <= floor ||
        !isfinite(acceleration) || acceleration <= 0 || !isfinite(terminal_speed) ||
        terminal_speed <= 0)
        return false;
    *s = (MarvelDropIn){start_z,0,floor,acceleration,terminal_speed,MARVEL_DROP_FALL,false};
    return true;
}

static void land(MarvelDropIn *s)
{
    s->phase = MARVEL_DROP_LAND;
    s->vz = 0;
}

/* Once armed by a collision-enabled update, the nested jump-fall state can
 * observe grounded descent. A clip end completes Land, not the entire spawn.
 * The next sequence update alone emits the enter-combat event. */
bool marvel_dropin_update(MarvelDropIn *s, bool collision_enabled, bool grounded,
        bool has_land_clip, bool land_clip_finished)
{
    if (!s)
        return false;
    switch (s->phase) {
    case MARVEL_DROP_FALL:
        if (!s->collision_update_seen) {
            s->collision_update_seen = collision_enabled;
        } else if (collision_enabled && grounded && s->vz <= 0) {
            land(s);
        }
        break;
    case MARVEL_DROP_LAND:
        if (!has_land_clip || land_clip_finished)
            s->phase = MARVEL_DROP_IDLE;
        break;
    case MARVEL_DROP_IDLE:
        s->phase = MARVEL_DROP_COMBAT;
        return true;
    case MARVEL_DROP_COMBAT:
        break;
    }
    return false;
}

/* Only the isolated authored flat-floor path. The vertical speed target is
 * down; new speed applies before advancing position. */
bool marvel_dropin_physics(MarvelDropIn *s, float dt, bool clamp_ground)
{
    if (!s || !isfinite(dt) || dt < 0)
        return false;
    if (s->phase != MARVEL_DROP_FALL)
        return true;
    float dv = s->acceleration*dt;
    if (!isfinite(dv))
        return false;
    float v = fmaxf(-s->terminal_speed,s->vz-dv);
    float z = s->z+v*dt;
    if (!isfinite(z))
        return false;
    if (clamp_ground && z <= s->floor) {
        z = s->floor;
        v = 0;
    }
    s->z = z;
    s->vz = v;
    return true;
}

/* This strict recovery branch is distinct from ordinary floor clamping and
 * never fires when the collision result is exactly at the saved fall target. */
bool marvel_dropin_recover_below_target(MarvelDropIn *s)
{
    if (!s || s->phase != MARVEL_DROP_FALL || !(s->z < s->floor))
        return false;
    s->z = s->floor;
    land(s);
    return true;
}

#ifdef MARVEL_ENEMY_DROPIN_TEST
#include <stdio.h>
#include <stdlib.h>
#define ASSERT(x) do { if (!(x)) { fprintf(stderr,"drop-in check line %d\n",__LINE__); return EXIT_FAILURE; } } while (0)
int main(void)
{
    MarvelDropIn s;
    ASSERT(!marvel_dropin_start(&s,270,290,800,1800));
    ASSERT(marvel_dropin_start(&s,270,0,800,1800) && s.z == 290 && s.vz == 0);
    ASSERT(!marvel_dropin_update(&s,false,true,true,false) && s.phase == MARVEL_DROP_FALL);
    ASSERT(!s.collision_update_seen);
    ASSERT(!marvel_dropin_update(&s,true,true,true,false) && s.phase == MARVEL_DROP_FALL);
    ASSERT(s.collision_update_seen);
    for (int i=1; i<=50; ++i) {
        ASSERT(marvel_dropin_physics(&s,1.0f/60.0f,true));
        ASSERT(s.z>0 && s.phase == MARVEL_DROP_FALL);
    }
    ASSERT(fabsf(s.z-6.6667f)<0.002f && fabsf(s.vz+666.6667f)<0.002f);
    MarvelDropIn raw=s;
    ASSERT(marvel_dropin_physics(&raw,1.0f/60.0f,false));
    ASSERT(fabsf(raw.z+4.6667f)<0.002f && fabsf(raw.vz+680)<0.002f);
    ASSERT(marvel_dropin_recover_below_target(&raw) && raw.z == 0 && raw.phase == MARVEL_DROP_LAND);
    ASSERT(marvel_dropin_physics(&s,1.0f/60.0f,true) && s.z == 0 && s.vz == 0);
    ASSERT(!marvel_dropin_recover_below_target(&s) && s.phase == MARVEL_DROP_FALL);
    ASSERT(!marvel_dropin_update(&s,true,true,true,false) && s.phase == MARVEL_DROP_LAND);
    ASSERT(!marvel_dropin_update(&s,true,true,true,false) && s.phase == MARVEL_DROP_LAND);
    ASSERT(!marvel_dropin_update(&s,true,true,true,true) && s.phase == MARVEL_DROP_IDLE);
    ASSERT(marvel_dropin_update(&s,true,true,true,false) && s.phase == MARVEL_DROP_COMBAT);
    ASSERT(!marvel_dropin_update(&s,true,true,true,false));
    puts("PASS: explicit drop trigger, 51-step fall, Land gate and one combat entry.");
    return EXIT_SUCCESS;
}
#endif
