#ifndef MARVEL_ATTACK_NATIVE_ANIM_H
#define MARVEL_ATTACK_NATIVE_ANIM_H

#include "animdata.h"
#include "marvel_pack_provenance.h"
#include <limits.h>
#include <math.h>
#include <stdint.h>

typedef struct {
    MarvelPackLease lease;
    uint64_t expected_manifest_key;
    uint32_t verified_clip_count;
} MarvelAttackAnimBinding;

typedef enum {
    MARVEL_ATTACK_NAME_UNVERIFIED = 0,
    MARVEL_ATTACK_NAME_BOUND,
    MARVEL_ATTACK_NAME_PROVEN_ABSENT
} MarvelAttackAnimResolution;

typedef struct {
    MarvelAttackAnimResolution resolution;
    int32_t ordinal;
} MarvelAttackAnimRef;

typedef enum {
    MARVEL_ATTACK_ANIM_UNBOUND = 0, /* unavailable/unverified lease, identity or clip */
    MARVEL_ATTACK_ANIM_INVALID,     /* malformed admitted source/provider data */
    MARVEL_ATTACK_ANIM_READY,
    MARVEL_ATTACK_ANIM_APPLIED,
    MARVEL_ATTACK_ANIM_NO_DURATION,
    MARVEL_ATTACK_ANIM_HAS_DURATION
} MarvelAttackAnimResult;

static inline MarvelAttackAnimResult marvel_attack_anim_pack(const Animator *a,
    const MarvelAttackAnimBinding *b, const AnimSet **out)
{
#ifdef TMNX_MARVEL_PACK_PROVENANCE
    MarvelPackBorrow view;
    if (!a || !b || !out || !b->lease.load_generation ||
        !marvelNativeBorrowPack(b->lease, &view) || !view.set ||
        view.verified_manifest_key != b->expected_manifest_key || a->set != view.set)
        return MARVEL_ATTACK_ANIM_UNBOUND;
    const AnimSet *s = view.set;
    if (!s->hdr || !s->anims || !s->frames || !s->strings ||
        !b->verified_clip_count || b->verified_clip_count > (uint32_t)INT_MAX ||
        s->hdr->animCount != b->verified_clip_count)
        return MARVEL_ATTACK_ANIM_INVALID;
    *out = s;
    return MARVEL_ATTACK_ANIM_READY;
#else
    (void)a; (void)b; (void)out;
    return MARVEL_ATTACK_ANIM_UNBOUND;
#endif
}

static inline bool marvel_attack_anim_valid_clip(const AnimSet *s, int32_t id)
{
    if (id < 0 || (uint32_t)id >= s->hdr->animCount) return false;
    const TanmAnim *c = &s->anims[id];
    return c->frameCount && c->firstFrame <= s->hdr->frameCount &&
        c->frameCount <= s->hdr->frameCount - c->firstFrame;
}

static inline MarvelAttackAnimResult marvel_attack_anim_current(const Animator *a,
    const MarvelAttackAnimBinding *b, const AnimSet **set)
{
    const MarvelAttackAnimResult rc = marvel_attack_anim_pack(a, b, set);
    if (rc != MARVEL_ATTACK_ANIM_READY) return rc;
    if (!marvel_attack_anim_valid_clip(*set, a->anim) || a->frame < 0 ||
        (uint32_t)a->frame >= (*set)->anims[a->anim].frameCount)
        return MARVEL_ATTACK_ANIM_INVALID;
    return MARVEL_ATTACK_ANIM_READY;
}

/* Only the base attack route's keepFrame=false / speed=1 stock call. */
static inline MarvelAttackAnimResult marvel_attack_anim_play_base(Animator *a,
    const MarvelAttackAnimBinding *b, MarvelAttackAnimRef requested)
{
    const AnimSet *set;
    MarvelAttackAnimResult rc = marvel_attack_anim_current(a, b, &set);
    if (rc != MARVEL_ATTACK_ANIM_READY) return rc;
    if (requested.resolution == MARVEL_ATTACK_NAME_UNVERIFIED)
        return MARVEL_ATTACK_ANIM_UNBOUND;
    if (requested.resolution != MARVEL_ATTACK_NAME_BOUND &&
        requested.resolution != MARVEL_ATTACK_NAME_PROVEN_ABSENT)
        return MARVEL_ATTACK_ANIM_INVALID;

    const int old = a->anim;
    if (requested.resolution == MARVEL_ATTACK_NAME_BOUND) {
        if (!marvel_attack_anim_valid_clip(set, requested.ordinal))
            return MARVEL_ATTACK_ANIM_INVALID;
        animatorSetAnim(a, requested.ordinal);
        rc = marvel_attack_anim_current(a, b, &set);
        if (rc != MARVEL_ATTACK_ANIM_READY) return rc;
    }
    /* Managed Play snapshots old ID and tests actual ID after selection.
     * A proven lookup miss never calls the native -1 setter. */
    if (a->anim == old) {
        animatorReplay(a); /* managed Replay(false): retain reverse mode */
        rc = marvel_attack_anim_current(a, b, &set);
        if (rc != MARVEL_ATTACK_ANIM_READY) return rc;
    }
    a->playSpeed = 1.0f;
    return MARVEL_ATTACK_ANIM_APPLIED;
}

typedef enum {
    MARVEL_ATTACK_LOOP_NONE = 0,
    MARVEL_ATTACK_LOOP_ROUNDS = 1,
    MARVEL_ATTACK_LOOP_SECONDS = 2
} MarvelAttackLoopMode;

typedef struct {
    MarvelAttackLoopMode mode; /* from actual selected typed AttackAnimationGroup */
    MarvelAttackAnimRef loop;
    int32_t repeat_count;
    float seconds;
    bool authored_frame_times_verified; /* exact same loop and packed generation */
} MarvelAttackLoopSpec;

/* out is touched only for HAS_DURATION. The real caller supplies a NULL
 * Animator only if the source owner truly returns no GetAttackAnimator. */
static inline MarvelAttackAnimResult marvel_attack_anim_loop_duration(const Animator *a,
    const MarvelAttackAnimBinding *b, const MarvelAttackLoopSpec *group, float *out)
{
    if (!group || !out) return MARVEL_ATTACK_ANIM_INVALID;
    switch (group->mode) {
    case MARVEL_ATTACK_LOOP_ROUNDS: {
        if (!a) return MARVEL_ATTACK_ANIM_NO_DURATION;
        const AnimSet *set;
        const MarvelAttackAnimResult rc = marvel_attack_anim_pack(a, b, &set);
        if (rc != MARVEL_ATTACK_ANIM_READY) return rc;
        if (group->loop.resolution == MARVEL_ATTACK_NAME_PROVEN_ABSENT)
            return MARVEL_ATTACK_ANIM_NO_DURATION;
        if (group->loop.resolution == MARVEL_ATTACK_NAME_UNVERIFIED ||
            !group->authored_frame_times_verified)
            return MARVEL_ATTACK_ANIM_UNBOUND;
        if (group->loop.resolution != MARVEL_ATTACK_NAME_BOUND ||
            !marvel_attack_anim_valid_clip(set, group->loop.ordinal))
            return MARVEL_ATTACK_ANIM_INVALID;
        const float seconds = animDurationOf(a, group->loop.ordinal) * (float)group->repeat_count;
        if (!isfinite(seconds)) return MARVEL_ATTACK_ANIM_INVALID;
        *out = seconds;
        return MARVEL_ATTACK_ANIM_HAS_DURATION;
    }
    case MARVEL_ATTACK_LOOP_SECONDS:
        /* Managed path does not query Animator or loop presence in this mode. */
        if (!isfinite(group->seconds)) return MARVEL_ATTACK_ANIM_INVALID;
        *out = group->seconds;
        return MARVEL_ATTACK_ANIM_HAS_DURATION;
    case MARVEL_ATTACK_LOOP_NONE:
    default: /* managed switch defaults to nullable absent */
        return MARVEL_ATTACK_ANIM_NO_DURATION;
    }
}
#endif
