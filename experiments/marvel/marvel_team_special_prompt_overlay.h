#ifndef MARVEL_TEAM_SPECIAL_PROMPT_OVERLAY_H
#define MARVEL_TEAM_SPECIAL_PROMPT_OVERLAY_H
#include "animdata.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    float team_hold_delay;
    float team_hold_duration;
} MarvelTeamPromptSettings;

/* Borrow real Player/Scene post-gameplay values; no mutation or owner lookup here. */
typedef struct {
    bool special_held;
    bool special_already_released;
    uint32_t scene_player_count;
    uint32_t waiting_player_ids_count;
    float held_seconds;
    float scene_freeze_duration;
    /* True when PostTick chooses InitiateSpecialActivationFreeze over UpdateSpecialHold. */
    bool initiates_activation_freeze;
} MarvelTeamPromptRead;

typedef enum {
    MARVEL_TEAM_PROMPT_UNSUPPORTED = 0,
    MARVEL_TEAM_PROMPT_UNCHANGED,
    MARVEL_TEAM_PROMPT_HIDDEN,
    MARVEL_TEAM_PROMPT_ADVANCED
} MarvelTeamPromptTickResult;

static inline MarvelTeamPromptTickResult marvel_team_prompt_after_player_post_tick(
    Animator *owner_animator, uint8_t *owner_alpha,
    const MarvelTeamPromptRead *live, const MarvelTeamPromptSettings *settings, float dt)
{
    if (!live || !isfinite(live->scene_freeze_duration))
        return MARVEL_TEAM_PROMPT_UNSUPPORTED;
    if (live->scene_freeze_duration > 0.0f || live->initiates_activation_freeze)
        return MARVEL_TEAM_PROMPT_UNCHANGED;
    if (!owner_animator || !owner_alpha)
        return MARVEL_TEAM_PROMPT_UNSUPPORTED;
    if (!live->special_held || live->special_already_released || live->scene_player_count <= 1) {
        /* Retail sets Visible=false, NOT Animator.Stop. No timer change. */
        owner_animator->visible = false;
        return MARVEL_TEAM_PROMPT_HIDDEN;
    }
    if (!owner_animator->set || !owner_animator->set->hdr ||
        owner_animator->anim < 0 || owner_animator->anim >= owner_animator->set->hdr->animCount ||
        !settings || !isfinite(settings->team_hold_delay) ||
        !isfinite(settings->team_hold_duration) || settings->team_hold_duration <= 0.0f ||
        !isfinite(live->held_seconds) || !isfinite(dt) || dt < 0.0f)
        return MARVEL_TEAM_PROMPT_UNSUPPORTED;
    const char *name = live->waiting_player_ids_count <= 1 ? "Teamattack1" : "Teamattack2";
    const bool restart = !owner_animator->visible || strcmp(animatorName(owner_animator), name) != 0;
    if (restart) {
        const int clip = animFind(owner_animator->set, name);
        if (clip < 0 || clip >= owner_animator->set->hdr->animCount ||
            !owner_animator->set->anims[clip].frameCount ||
            strcmp(animString(owner_animator->set, owner_animator->set->anims[clip].name), name) != 0)
            return MARVEL_TEAM_PROMPT_UNSUPPORTED;
        owner_animator->visible = true;
        animatorSetAnim(owner_animator, clip);
        animatorReset(owner_animator);
    }
    float amount = (live->held_seconds - settings->team_hold_delay) / settings->team_hold_duration;
    if (amount < 0.0f) amount = 0.0f;
    if (amount > 1.0f) amount = 1.0f;
    /* Paris ColorHelper.WithAlpha → FNA Color(float,float,float,float): clamp then truncate. */
    *owner_alpha = (uint8_t)(amount * 255.0f);
    animatorTick(owner_animator, dt);
    return MARVEL_TEAM_PROMPT_ADVANCED;
}

typedef struct {
    float x, y, z;
    float id_offset_x, id_offset_y;
    float raw_spawn_id_seconds;
    bool facing_right;
} MarvelTeamPromptAnchor;

typedef struct {
    float world_x, world_y;
    uint32_t frame;
    uint8_t rgba[4];
} MarvelTeamPromptDraw;

static inline float marvel_team_prompt_visible_spawn_id_y_adjustment(const Animator *a)
{
    return a && a->visible ? 10.0f : 0.0f;
}

/* Called inside the already active original Player overlay, after the spawn ID.
 * Caller supplies actual resolved sheet/variant/palette to existing animation draw. */
static inline bool marvel_team_prompt_read_draw(const Animator *a, uint8_t owner_alpha,
    const MarvelTeamPromptAnchor *in, MarvelTeamPromptDraw *out)
{
    if (!a || !a->visible || !a->set || !a->set->hdr || !in || !out ||
        a->anim < 0 || a->anim >= a->set->hdr->animCount ||
        a->frame < 0 || a->frame >= a->set->anims[a->anim].frameCount)
        return false;
    *out = (MarvelTeamPromptDraw){
        .world_x = in->x + (in->facing_right ? in->id_offset_x : -in->id_offset_x),
        .world_y = ((in->y - in->z) + in->id_offset_y) +
                   (in->raw_spawn_id_seconds > 0.0f ? -6.0f : 0.0f),
        .frame = animatorFrame(a),
        .rgba = {255u, 255u, 255u, owner_alpha}
    };
    return true;
}
#endif
