#ifndef MARVEL_NATIVE_CUTSCENE_CAMERA_START_H
#define MARVEL_NATIVE_CUTSCENE_CAMERA_START_H
#include "cutscene.h"
#include <stddef.h>

typedef enum {
    MARVEL_CAM_START_UNBOUND=0, MARVEL_CAM_START_NO, MARVEL_CAM_START_YES
} MarvelCameraStartPredicate;

typedef struct {
    const CutscenePlayer *player;
    const Scene *scene;
    const LvlCutsceneAction *actions;
    const CutsceneCast *casts;
    size_t action_count, cast_count;
    /* Real leased effective action prefix + verified exact cast/source mapping.
       Not a path checksum, native role string, or manual caller preference. */
    bool scoped_ordered_action_and_cast_identity;
    void *ctx;
    MarvelCameraStartPredicate (*live_base_cast_is_camera)(
        void *, const CutscenePlayer *, size_t action_ordinal,
        const LvlCutsceneAction *, const CutsceneCast *nullable_actual_native_cast);
} MarvelCameraStartProof;

static inline MarvelCameraStartPredicate marvel_native_cutscene_moves_camera_at_start(
    const CutscenePlayer *cp, const MarvelCameraStartProof *proof)
{
    if (!cp || !cp->cs || !cp->scene || !proof || !proof->scoped_ordered_action_and_cast_identity ||
        proof->player != cp || proof->scene != cp->scene ||
        proof->actions != cp->actionData || proof->casts != cp->casts ||
        cp->cs->actionCount < 0 || cp->cs->castCount < 0 ||
        (size_t)cp->cs->actionCount != proof->action_count ||
        (size_t)cp->cs->castCount != proof->cast_count ||
        (proof->action_count && !cp->actionData) || (proof->cast_count && !cp->casts))
        return MARVEL_CAM_START_UNBOUND;

    for (size_t i = 0; i < proof->action_count; ++i) {
        const LvlCutsceneAction *a = &cp->actionData[i];
        if (a->kind == CS_EASING_TRANSLATION || a->kind == CS_TELEPORT) {
            if (!proof->live_base_cast_is_camera || a->cast < -1 ||
                (a->cast >= 0 && (size_t)a->cast >= proof->cast_count))
                return MARVEL_CAM_START_UNBOUND;
            const CutsceneCast *cast = a->cast < 0 ? NULL : &cp->casts[a->cast];
            const MarvelCameraStartPredicate got =
                proof->live_base_cast_is_camera(proof->ctx, cp, i, a, cast);
            if (got == MARVEL_CAM_START_YES) return got;
            if (got != MARVEL_CAM_START_NO) return MARVEL_CAM_START_UNBOUND;
        }
        if (a->blocking) return MARVEL_CAM_START_NO;
    }
    return MARVEL_CAM_START_NO;
}
#endif
