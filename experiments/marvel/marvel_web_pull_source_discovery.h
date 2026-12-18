#ifndef MARVEL_WEB_PULL_SOURCE_DISCOVERY_H
#define MARVEL_WEB_PULL_SOURCE_DISCOVERY_H
#include "animdata.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const AnimSet *native_tip_set;       /* existing dataSet result, same authored set */
    uint32_t actual_idle_clip, actual_graze_clip; /* authoritatively mapped after pack/subset */
    const void *source_atlas_schema;     /* verified same set's separate metadata provider */
} MarvelWebPullDiscovered;

typedef struct {
    const char *authored_set_path;      /* typed WebUsingPlayer/GhostRider asset reference */
    const char *authored_idle_id, *authored_graze_id;
    bool actual_can_activate;
} MarvelWebPullAssetDemand;

/* Native profile wrapper resolves canonical path through existing manifest/dataSet,
 * returns true only with the real resolved clip identities. It may provide NULL
 * source_atlas_schema for an ordinary tip-only record; do not enable rope then. */
typedef bool (*MarvelWebPullMetadataBinder)(void *, const MarvelWebPullAssetDemand *, MarvelWebPullDiscovered *);

static inline bool marvel_web_pull_discover_metadata(const MarvelWebPullAssetDemand *owner,
    MarvelWebPullMetadataBinder bind, void *ctx, MarvelWebPullDiscovered *out)
{
    if (!owner || !owner->actual_can_activate || !owner->authored_set_path ||
        !*owner->authored_set_path || !owner->authored_idle_id || !*owner->authored_idle_id ||
        !owner->authored_graze_id || !*owner->authored_graze_id || !bind || !out) return false;
    MarvelWebPullDiscovered staged = {0};
    if (!bind(ctx, owner, &staged) || !staged.native_tip_set || !staged.native_tip_set->hdr ||
        !staged.native_tip_set->anims ||
        staged.actual_idle_clip >= staged.native_tip_set->hdr->animCount ||
        staged.actual_graze_clip >= staged.native_tip_set->hdr->animCount ||
        !staged.native_tip_set->anims[staged.actual_idle_clip].frameCount ||
        !staged.native_tip_set->anims[staged.actual_graze_clip].frameCount) return false;
    *out = staged;
    return true;
}

/* CurrentAnimationTextureID is a variant, not palette index. Real source upper
 * fallback to atlas texture 0 mirrors Animator2dData.TryGetDrawArguments. */
static inline bool marvel_web_pull_source_texture(uint32_t base_count, int32_t variant,
    uint32_t texture_id, uint32_t texture_count, uint32_t *out)
{
    if (!texture_count || variant < 0 || !out) return false;
    const uint64_t i = (uint64_t)(uint32_t)variant * base_count + texture_id;
    *out = i < texture_count ? (uint32_t)i : 0;
    return true;
}

typedef struct { uint32_t x, y, w, h; } MarvelWebPullUV;

/* Axis1 horizontal slices used by recovered rope path. Bounds the actual source
 * request against entire source texture only: never trims at the frame edge.
 * Caller computes stock draw count from CurrentLength and wrap state separately. */
static inline bool marvel_web_pull_source_slice(MarvelWebPullUV full_source_frame,
    uint32_t source_texture_w, uint32_t source_texture_h, uint32_t thickness,
    uint32_t slice_index, MarvelWebPullUV *out)
{
    if (!full_source_frame.w || !full_source_frame.h || !source_texture_w ||
        !source_texture_h || !thickness || !out) return false;
    const uint64_t stride = ((uint64_t)slice_index * thickness) % full_source_frame.w;
    const uint64_t x = (uint64_t)full_source_frame.x + stride;
    const uint32_t width = thickness < full_source_frame.w ? thickness : full_source_frame.w;
    if (x + width > source_texture_w ||
        (uint64_t)full_source_frame.y + full_source_frame.h > source_texture_h) return false;
    *out = (MarvelWebPullUV){(uint32_t)x, full_source_frame.y, width, full_source_frame.h};
    return true;
}
#endif
