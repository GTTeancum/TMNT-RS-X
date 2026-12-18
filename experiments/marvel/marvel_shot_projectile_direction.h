#ifndef MARVEL_SHOT_PROJECTILE_DIRECTION_H
#define MARVEL_SHOT_PROJECTILE_DIRECTION_H

#include "marvel_attack_native_anim.h"

typedef enum {
    MARVEL_SHOT_CLIP_UNVERIFIED = 0,
    MARVEL_SHOT_CLIP_AUTHORED_EMPTY,
    MARVEL_SHOT_CLIP_BOUND
} MarvelShotClipKind;

typedef struct {
    MarvelShotClipKind kind;
    int32_t ordinal; /* exact same asset native clip row; used only for BOUND */
    bool changed_row_semantics_verified; /* timing/loop/gates and stock-compatible native state */
    bool source_first_frame_has_no_messages;
} MarvelShotClip;

enum {
    MARVEL_SHOT_DEFAULT,
    MARVEL_SHOT_DIAGONAL_UP,
    MARVEL_SHOT_DIAGONAL_DOWN,
    MARVEL_SHOT_VERTICAL_UP,
    MARVEL_SHOT_VERTICAL_DOWN,
    MARVEL_SHOT_DIRECTION_CLIP_COUNT
};

typedef struct {
    MarvelAttackAnimBinding binding;
    uint64_t verified_shot_asset_identity;
    MarvelShotClip active[MARVEL_SHOT_DIRECTION_CLIP_COUNT];
    bool strict_2d; /* Shot.IsStrictly2D, not Scene.Is3D */
    bool diagonal_down_vertical_flip;
    bool vertical_down_vertical_flip;
    bool default_reverse_on_flip;
    bool row0_changed_row_semantics_verified;
    bool row0_source_first_frame_has_no_messages;
} MarvelShotFixedDirection;

typedef struct {
    uint64_t actual_shot_asset_identity;
    bool genuine_base_shot_normal;
    bool active_fixed_apply_phase;
} MarvelShotFixedOwner;

typedef enum {
    MARVEL_SHOT_DIRECTION_UNBOUND = 0,
    MARVEL_SHOT_DIRECTION_INVALID,
    MARVEL_SHOT_DIRECTION_UNSUPPORTED,
    MARVEL_SHOT_DIRECTION_READY,
    MARVEL_SHOT_DIRECTION_APPLIED
} MarvelShotDirectionResult;

typedef struct {
    unsigned slot;
    bool selected_vertical_flip; /* pre-owner result; the owner may XOR/replace */
    bool reverse_after_set;
} MarvelShotDirectionChoice;

/* Nonempty candidate must be genuinely bound to a physical native clip, never
 * a fallback. A candidate not inspected by retail need not be read here. */
static inline MarvelShotDirectionResult marvel_shot_direction_choice(
    const MarvelShotFixedDirection *m, float x, float y, float z,
    MarvelShotDirectionChoice *out)
{
    if (!m || !out || !isfinite(x) || !isfinite(y) || !isfinite(z))
        return MARVEL_SHOT_DIRECTION_INVALID;
    unsigned probe = MARVEL_SHOT_DEFAULT;
    if (m->strict_2d) {
        if (fabsf(z) > 0.55f)
            probe = z > 0.0f ? MARVEL_SHOT_DIAGONAL_UP : MARVEL_SHOT_DIAGONAL_DOWN;
    } else if (fabsf(x) > 0.3f) {
        if (y < 0.0f) probe = MARVEL_SHOT_DIAGONAL_UP;
        else if (y > 0.0f) probe = MARVEL_SHOT_DIAGONAL_DOWN;
    } else if (fabsf(y) > 0.7f) {
        probe = y < 0.0f ? MARVEL_SHOT_VERTICAL_UP : MARVEL_SHOT_VERTICAL_DOWN;
    }

    if (probe != MARVEL_SHOT_DEFAULT) {
        switch (m->active[probe].kind) {
        case MARVEL_SHOT_CLIP_BOUND: break;
        case MARVEL_SHOT_CLIP_AUTHORED_EMPTY: probe = MARVEL_SHOT_DEFAULT; break;
        case MARVEL_SHOT_CLIP_UNVERIFIED: return MARVEL_SHOT_DIRECTION_UNBOUND;
        default: return MARVEL_SHOT_DIRECTION_INVALID;
        }
    }
    switch (m->active[probe].kind) {
    case MARVEL_SHOT_CLIP_BOUND:
    case MARVEL_SHOT_CLIP_AUTHORED_EMPTY: break;
    case MARVEL_SHOT_CLIP_UNVERIFIED: return MARVEL_SHOT_DIRECTION_UNBOUND;
    default: return MARVEL_SHOT_DIRECTION_INVALID;
    }

    *out = (MarvelShotDirectionChoice){
        .slot = probe,
        .selected_vertical_flip =
            (probe == MARVEL_SHOT_DIAGONAL_DOWN && m->diagonal_down_vertical_flip) ||
            (probe == MARVEL_SHOT_VERTICAL_DOWN && m->vertical_down_vertical_flip),
        .reverse_after_set = probe == MARVEL_SHOT_DEFAULT && x < 0.0f &&
            m->default_reverse_on_flip
    };
    return MARVEL_SHOT_DIRECTION_READY;
}

/* No lifecycle/state mutation other than the existing registered Animator.
 * out is written only on APPLIED; caller owns real flip setters and base call. */
static inline MarvelShotDirectionResult marvel_shot_direction_apply(
    Animator *a, const MarvelShotFixedDirection *m,
    const MarvelShotFixedOwner *owner, float x, float y, float z,
    MarvelShotDirectionChoice *out)
{
    if (!a || !m || !owner || !out) return MARVEL_SHOT_DIRECTION_INVALID;
    if (!owner->actual_shot_asset_identity ||
        owner->actual_shot_asset_identity != m->verified_shot_asset_identity)
        return MARVEL_SHOT_DIRECTION_UNBOUND;
    if (!owner->genuine_base_shot_normal || !owner->active_fixed_apply_phase)
        return MARVEL_SHOT_DIRECTION_UNSUPPORTED;

    const AnimSet *set;
    MarvelAttackAnimResult pack = marvel_attack_anim_current(a, &m->binding, &set);
    if (pack == MARVEL_ATTACK_ANIM_UNBOUND) return MARVEL_SHOT_DIRECTION_UNBOUND;
    if (pack != MARVEL_ATTACK_ANIM_READY) return MARVEL_SHOT_DIRECTION_INVALID;

    MarvelShotDirectionChoice c;
    MarvelShotDirectionResult rc = marvel_shot_direction_choice(m, x, y, z, &c);
    if (rc != MARVEL_SHOT_DIRECTION_READY) return rc;
    const MarvelShotClip *p = &m->active[c.slot];
    const bool explicit_row0 = p->kind == MARVEL_SHOT_CLIP_AUTHORED_EMPTY;
    const int32_t row = explicit_row0 ? 0 : p->ordinal;
    if (!marvel_attack_anim_valid_clip(set, row))
        return MARVEL_SHOT_DIRECTION_INVALID;
    if (c.reverse_after_set) return MARVEL_SHOT_DIRECTION_UNSUPPORTED;

    if (a->anim != row) {
        const bool native_state_exact = explicit_row0 ?
            m->row0_changed_row_semantics_verified : p->changed_row_semantics_verified;
        const bool source_no_messages = explicit_row0 ?
            m->row0_source_first_frame_has_no_messages : p->source_first_frame_has_no_messages;
        const TanmFrame *first = &set->frames[set->anims[row].firstFrame];
        if (!native_state_exact || !source_no_messages || first->msgCount != 0)
            return MARVEL_SHOT_DIRECTION_UNSUPPORTED;
    }

    animatorSetAnim(a, row); /* direct setter, no animatorPlay/Replay or name lookup */
    *out = c;
    return MARVEL_SHOT_DIRECTION_APPLIED;
}
#endif
