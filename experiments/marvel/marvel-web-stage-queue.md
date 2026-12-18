# Narrow Marvel web admission in native Stage queue

Source only. TMNT main f9c48820a0e655d14800647e3165ed97195a81b6. No build/test/render/push.

Use Stage.c:263–292 existing DrawItem stable merge; equal keys keep append order. Stage.c:941–975 drops actors with missing primary set/primary-only reach before resolving the layer. For an admitted actual Marvel owner, use the same resolved layer/key even when its **native body item** is skipped; append candidate sibling records from the same source actor visit in actual phase order, not an after-all-actors append. Preserve ordinary body cull and original independent FSM/Component/late-tip visibility gates. Existing item preallocation 871 assumes at most four per actor; extend only for bounded admitted items, not a parallel queue.

For Swing and pull component use the proven existing actor native key only when real submitted priority is identical. A tip uses cached rank minus .0001 and may belong to another actor's layer. Preserve original cached rank provenance from actual selection, not a current newly sampled target. Stage.c:308–321 uses derived object rank, 24-bit quantization and a stable layer partition. For ordinary admitted layer, directly use exactly its final leaf calculation on actual emitted tip rank; avoid making fake Y or applying native regular overlay's wrong -.00001. Reject background, listOrder, missing/top/custom sort domains, invalid scene/layer provenance, and confidence gaps including rank beyond the admitted ordinary interval. Same-owner may still be valid where this direct-depth policy is not. Callers must not render Swing after a combined tinted body where exact FSM phase isn't available, put slices into vfxSet, or use a Hud/Flat pass. Source geometry and current phase providers still need true render bindings; don't enable on stock TMNT.

Known-final clip is half-open: right <= view.left, left >= view.right, etc means no coverage; zero area likewise. Use same shaped/rounded viewport coordinates for real rotated line rectangle (including thickness), slice and tip extent; not bare center or actor X. If safe bound is not known, do not falsely cull: let original renderer clip. Separate bound from native body cull. No recreation of native shader, render passes, raster, textures or asset owner.

## Materialize as marvel_web_stage_queue_policy.h

One typed carrier returning existing item key/layer/payload. No actual world/asset provider, enqueue, sort, or render here.

```c
#ifndef MARVEL_WEB_STAGE_QUEUE_POLICY_H
#define MARVEL_WEB_STAGE_QUEUE_POLICY_H
#include "marvel_web_presentation_geometry.h"
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

struct MarvelWebPullSlices; /* defined only by a real ordered slice provider */
typedef enum {
    MARVEL_WEB_AFTER_BODY_FSM,
    MARVEL_WEB_AFTER_FRONT_EQUIP_COMPONENT,
    MARVEL_WEB_AFTER_PLAYER_RENDER_TIP
} MarvelWebDrawPhase;
typedef enum {
    MARVEL_WEB_USE_OWNER_ITEM_KEY,
    MARVEL_WEB_USE_VERIFIED_NATIVE_RANK
} MarvelWebRankRoute;
typedef enum {
    MARVEL_WEB_QUEUE_SKIP, MARVEL_WEB_QUEUE_ADMIT, MARVEL_WEB_QUEUE_UNSUPPORTED
} MarvelWebQueueResult;
typedef struct { float left, top, right, bottom; } MarvelWebDrawBounds;

typedef struct {
    MarvelWebDrawPhase phase;
    union {
        const MarvelWebSwingDrawSource *swing;
        const struct MarvelWebPullSlices *pull_slices;
        const MarvelWebPullTip *tip;
    } source;
    bool actual_stock_phase_invoked;
    bool exact_native_phase_available;
    bool authored_resource_and_payload_retained;
    bool final_bounds_known;
    MarvelWebDrawBounds bounds;
    MarvelWebRankRoute route;
    uint16_t native_layer;
    double owner_existing_key;
    bool actual_owner_key_resolved;
} MarvelWebStagePayload;

typedef bool (*MarvelWebExistingRankKey)(const void *stage, uint16_t layer, float rank, double *key);
typedef struct {
    double existing_key;
    uint16_t native_layer;
    const MarvelWebStagePayload *payload;
} MarvelWebQueueAdmission;

static inline bool marvel_web_bounds_finite(const MarvelWebDrawBounds *b)
{
    return b && isfinite(b->left) && isfinite(b->top) && isfinite(b->right) &&
           isfinite(b->bottom) && b->left <= b->right && b->top <= b->bottom;
}
static inline MarvelWebQueueResult marvel_web_queue_admit(const MarvelWebStagePayload *p,
    const MarvelWebDrawBounds *viewport, const void *stage,
    MarvelWebExistingRankKey existing_native_direct_key, MarvelWebQueueAdmission *out)
{
    if (!p || !out) return MARVEL_WEB_QUEUE_UNSUPPORTED;
    if (!p->actual_stock_phase_invoked) return MARVEL_WEB_QUEUE_SKIP;
    if (!p->exact_native_phase_available || !p->authored_resource_and_payload_retained)
        return MARVEL_WEB_QUEUE_UNSUPPORTED;
    switch (p->phase) {
    case MARVEL_WEB_AFTER_BODY_FSM:
        if (!p->source.swing || p->route != MARVEL_WEB_USE_OWNER_ITEM_KEY)
            return MARVEL_WEB_QUEUE_UNSUPPORTED;
        break;
    case MARVEL_WEB_AFTER_FRONT_EQUIP_COMPONENT:
        if (!p->source.pull_slices || p->route != MARVEL_WEB_USE_OWNER_ITEM_KEY)
            return MARVEL_WEB_QUEUE_UNSUPPORTED;
        break;
    case MARVEL_WEB_AFTER_PLAYER_RENDER_TIP:
        if (!p->source.tip || p->route != MARVEL_WEB_USE_VERIFIED_NATIVE_RANK)
            return MARVEL_WEB_QUEUE_UNSUPPORTED;
        break;
    default:
        return MARVEL_WEB_QUEUE_UNSUPPORTED;
    }
    if (p->final_bounds_known && viewport) {
        const MarvelWebDrawBounds *b = &p->bounds;
        if (!marvel_web_bounds_finite(b) || !marvel_web_bounds_finite(viewport))
            return MARVEL_WEB_QUEUE_UNSUPPORTED;
        if (b->left == b->right || b->top == b->bottom ||
            viewport->left == viewport->right || viewport->top == viewport->bottom ||
            b->right <= viewport->left || b->left >= viewport->right ||
            b->bottom <= viewport->top || b->top >= viewport->bottom)
            return MARVEL_WEB_QUEUE_SKIP;
    }
    double key;
    if (p->route == MARVEL_WEB_USE_OWNER_ITEM_KEY) {
        if (!p->actual_owner_key_resolved || !isfinite(p->owner_existing_key))
            return MARVEL_WEB_QUEUE_UNSUPPORTED;
        key = p->owner_existing_key;
    } else {
        if (!existing_native_direct_key || !stage || !isfinite(p->source.tip->render_priority) ||
            !existing_native_direct_key(stage, p->native_layer, p->source.tip->render_priority, &key) ||
            !isfinite(key)) return MARVEL_WEB_QUEUE_UNSUPPORTED;
    }
    *out = (MarvelWebQueueAdmission){key, p->native_layer, p};
    return MARVEL_WEB_QUEUE_ADMIT;
}
#endif
```

## Optional native Stage.c final leaf (smallest reuse patch)

Factor baseline stage.c:320–321 exactly as below, then use return ordinaryDepthKey(priority,pr,p0,h,count) in original ObjectSortKey. Existing Float P/quant order does not change. Only a real product adapter with already verified source layer/priority-domain provenance supplies the direct resolver below; missing layers, pits with incomparable provenance, special list order and cross-layer ordering are unsupported rather than silently guessed.

```c
static double ordinaryDepthKey(int priority, float pr, float p0, float h, int count)
{
    double d = floor((double)pr * 16777215.0 + 0.5),
           d0 = floor((double)p0 * 16777215.0 + 0.5);
    return priority * 100000.0 + (d0 - d) * (2.0 * (double)h * (double)count / 16777215.0);
}
static bool marvelOrdinaryRankKey(const void *stage, uint16_t layer, float pr, double *key)
{
    const Stage *st = stage;
    if (!st || !st->hdr || !st->priorities || !key || st->listOrder ||
        layer >= st->hdr->priorityCount || st->priorities[layer].background || !isfinite(pr))
        return false;
    const int count = st->hdr->priorityCount;
    const float h = (float)st->hdr->playfieldH;
    if (count <= 0 || h <= 0.0f) return false;
    const float step = 1.0f / (float)count;
    float value = 1.0f - (float)layer * step;
    value = value < 0 ? 0 : value > 1 ? 1 : value;
    const float p0 = value + 0.5f * step;
    if (pr < 0.0f || pr > 1.0f || pr < value || pr > p0) return false;
    *key = ordinaryDepthKey(layer, pr, p0, h, count);
    return true;
}
```

No compile, test, actual bind or feature enablement. Existing layer resolver must supply actual same-owner key and direct-tip rank provenance; optional analytical rank converter does not resolve or guess a layer.
