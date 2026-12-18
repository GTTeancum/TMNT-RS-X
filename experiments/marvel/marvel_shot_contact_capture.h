#ifndef MARVEL_SHOT_CONTACT_CAPTURE_H
#define MARVEL_SHOT_CONTACT_CAPTURE_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t scene_id, scene_generation, actor_id, actor_generation;
    uint64_t body_id, body_generation, continuity;
    uint64_t body_step;
} MarvelContactIdentity;

typedef struct {
    uint64_t body_id, generation;
} MarvelContactPushedBody;

typedef struct { float x, y, z; } MarvelContactVec;

typedef enum {
    MARVEL_CONTACT_NOT_OBSERVED = 0, /* no valid step/lifetime or not observed */
    MARVEL_CONTACT_UNSUPPORTED,     /* observed or relevant, but source equivalence unproven */
    MARVEL_CONTACT_EXACT
} MarvelContactAvailability;

typedef enum {
    MARVEL_CONTACT_PLAYFIELD_AGGREGATE = 0,
    MARVEL_CONTACT_CAMERA,
    MARVEL_CONTACT_PUSHED,
    MARVEL_CONTACT_CHANNEL_COUNT
} MarvelContactChannel;

typedef struct {
    MarvelContactIdentity identity;
    bool established_completed_body_step; /* actual owner certifies phase *and* lifetime */
    MarvelContactAvailability channel[MARVEL_CONTACT_CHANNEL_COUNT];
} MarvelContactCaptureProof;

typedef struct {
    MarvelContactIdentity identity;
    MarvelContactAvailability channel[MARVEL_CONTACT_CHANNEL_COUNT];
    MarvelContactVec aggregate, camera;
    MarvelContactPushedBody pushed; /* EXACT and both zero means confirmed no body */
} MarvelContactSnapshot;

static inline bool marvel_contact_identity_present(MarvelContactIdentity k)
{
    return k.scene_id && k.scene_generation && k.actor_id && k.actor_generation &&
           k.body_id && k.body_generation && k.continuity && k.body_step;
}

static inline bool marvel_contact_lifetime_same(MarvelContactIdentity a, MarvelContactIdentity b)
{
    return a.scene_id == b.scene_id && a.scene_generation == b.scene_generation &&
           a.actor_id == b.actor_id && a.actor_generation == b.actor_generation &&
           a.body_id == b.body_id && a.body_generation == b.body_generation &&
           a.continuity == b.continuity;
}

static inline bool marvel_contact_identity_same(MarvelContactIdentity a, MarvelContactIdentity b)
{
    return marvel_contact_lifetime_same(a, b) && a.body_step == b.body_step;
}

static inline void marvel_contact_invalidate(MarvelContactSnapshot *s)
{
    if (s) *s = (MarvelContactSnapshot){0};
}

/* Pass actual native field value only for an EXACT proven channel. NULL for a
 * channel is not an exact zero. For known no pushed body pass a real {0,0}
 * proof value, distinct from no supplied reference. Return true for recording
 * the phase, not for channel parity (the per-channel result owns that). */
static inline bool marvel_contact_capture(
    MarvelContactSnapshot *s, const MarvelContactCaptureProof *p,
    const MarvelContactVec *aggregate, const MarvelContactVec *camera,
    const MarvelContactPushedBody *pushed)
{
    if (!s) return false;
    if (!p || !p->established_completed_body_step ||
        !marvel_contact_identity_present(p->identity)) {
        marvel_contact_invalidate(s);
        return false;
    }

    if (marvel_contact_lifetime_same(s->identity, p->identity) &&
        p->identity.body_step <= s->identity.body_step)
        return false; /* don't replace accepted data with duplicate/older observation */

    MarvelContactSnapshot next = { .identity = p->identity };
    for (unsigned i = 0; i < MARVEL_CONTACT_CHANNEL_COUNT; ++i) {
        switch (p->channel[i]) {
        case MARVEL_CONTACT_NOT_OBSERVED:
        case MARVEL_CONTACT_UNSUPPORTED:
        case MARVEL_CONTACT_EXACT:
            next.channel[i] = p->channel[i];
            break;
        default:
            marvel_contact_invalidate(s);
            return false;
        }
    }
    if (next.channel[MARVEL_CONTACT_PLAYFIELD_AGGREGATE] == MARVEL_CONTACT_EXACT) {
        if (!aggregate || !isfinite(aggregate->x) || !isfinite(aggregate->y) || !isfinite(aggregate->z))
            next.channel[MARVEL_CONTACT_PLAYFIELD_AGGREGATE] = MARVEL_CONTACT_UNSUPPORTED;
        else next.aggregate = *aggregate;
    }
    if (next.channel[MARVEL_CONTACT_CAMERA] == MARVEL_CONTACT_EXACT) {
        if (!camera || !isfinite(camera->x) || !isfinite(camera->y) || !isfinite(camera->z))
            next.channel[MARVEL_CONTACT_CAMERA] = MARVEL_CONTACT_UNSUPPORTED;
        else next.camera = *camera;
    }
    if (next.channel[MARVEL_CONTACT_PUSHED] == MARVEL_CONTACT_EXACT) {
        if (!pushed || ((pushed->body_id != 0) != (pushed->generation != 0)))
            next.channel[MARVEL_CONTACT_PUSHED] = MARVEL_CONTACT_UNSUPPORTED;
        else next.pushed = *pushed;
    }

    *s = next;
    return true;
}

static inline MarvelContactAvailability marvel_contact_vector(
    const MarvelContactSnapshot *s, MarvelContactIdentity expected,
    MarvelContactChannel c, MarvelContactVec *out)
{
    if (!s || !out || !marvel_contact_identity_present(expected) ||
        !marvel_contact_identity_same(s->identity, expected))
        return MARVEL_CONTACT_NOT_OBSERVED;
    if (c != MARVEL_CONTACT_PLAYFIELD_AGGREGATE && c != MARVEL_CONTACT_CAMERA)
        return MARVEL_CONTACT_UNSUPPORTED;
    if (s->channel[c] == MARVEL_CONTACT_EXACT)
        *out = c == MARVEL_CONTACT_CAMERA ? s->camera : s->aggregate;
    return s->channel[c];
}

static inline MarvelContactAvailability marvel_contact_pushed_borrow(
    const MarvelContactSnapshot *s, MarvelContactIdentity expected, MarvelContactPushedBody *out)
{
    if (!s || !out || !marvel_contact_identity_present(expected) ||
        !marvel_contact_identity_same(s->identity, expected))
        return MARVEL_CONTACT_NOT_OBSERVED;
    if (s->channel[MARVEL_CONTACT_PUSHED] == MARVEL_CONTACT_EXACT) *out = s->pushed;
    return s->channel[MARVEL_CONTACT_PUSHED];
}
#endif
