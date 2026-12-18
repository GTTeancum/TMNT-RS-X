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
