#ifndef MARVEL_NATIVE_FACTORY_CAST_UNAPPLIED_H
#define MARVEL_NATIVE_FACTORY_CAST_UNAPPLIED_H
#include <stdint.h>
#include "cutscene.h"

typedef enum {
    MARVEL_CAST_UNAVAILABLE = 0,
    MARVEL_CAST_KNOWN_NULL,
    MARVEL_CAST_BOUND
} MarvelCastState;

typedef struct {
    SceneObject* object;              /* existing factory storage, never owned here */
    Scene* scene;
    const LvlObject* row;             /* exact row of authenticated Level blob */
    ObjectKind native_kind;
} MarvelFactoryObservation;

static inline bool marvel_live_member(const Scene* s, const SceneObject* o)
{
    if (!s || !o || s->objectCount < 0 || s->objectCount > SCENE_MAX_OBJECTS)
        return false;
    const int i = o->index;
    return i >= 0 && i < s->objectCount && s->objects[i] == o;
}

/* Call only at the exact constructor branch, for authenticated unique plan slots. */
static inline bool marvel_observe_factory_append(
    MarvelFactoryObservation* out, Scene* s, int previous_count,
    const LvlObject* row, SceneObject* actual, ObjectKind expected_native_kind)
{
    if (!out) return false;
    *out = (MarvelFactoryObservation){0};
    if (!s || !row || !actual || previous_count < 0 ||
        previous_count >= SCENE_MAX_OBJECTS || s->objectCount != previous_count + 1 ||
        !marvel_live_member(s, actual) || actual->index != previous_count ||
        actual->kind != expected_native_kind || actual->name != row->name ||
        !actual->initialized || actual->pooled || actual->transient)
        return false;
    for (int i = 0; i < previous_count; ++i)
        if (s->objects[i] == actual) return false;  /* actual reused constructor storage */
    *out = (MarvelFactoryObservation){ actual, s, row, expected_native_kind };
    return true;
}

typedef struct {
    uint64_t level_generation;        /* nonzero, issued by actual active Level owner */
    const CutscenePlayer* controller; /* exact materialized controller; store only after admitted */
    const CutsceneCast* slot;       /* actual bound slot, not just a shared row */
    const LvlCutsceneCast* cast_row;  /* exact existing cp->casts[j].data, from accepted ordinal */
    const Scene* scene;
    MarvelCastState state;
    MarvelFactoryObservation actor;  /* zero for authenticated KnownNull */
} MarvelCastReceipt;

/* Caller first proves current generation/owner/point-in-time cast membership
   corresponds to source-observed ordinary binding. For reused rooms, it must
   own the live resolution epoch too; no lifetime inferred here. */
static inline MarvelCastState marvel_borrow_existing_cast(
    const MarvelCastReceipt* r, uint64_t current_generation,
    const CutscenePlayer* cp, const CutsceneCast* actual, SceneObject** target)
{
    if (!target) return MARVEL_CAST_UNAVAILABLE;
    *target = NULL;
    if (!r || !current_generation || r->level_generation != current_generation ||
        !cp || !actual || actual != r->slot || r->controller != cp || r->scene != cp->scene ||
        !actual->data || actual->data != r->cast_row ||
        actual->data->kind != CS_CAST_GAMEOBJECT || !marvel_live_member(r->scene, &cp->proxy.obj))
        return MARVEL_CAST_UNAVAILABLE;
    if (r->state == MARVEL_CAST_KNOWN_NULL && !r->actor.object &&
        !r->actor.row && !r->actor.scene)
        return MARVEL_CAST_KNOWN_NULL;
    if (r->state != MARVEL_CAST_BOUND || !r->actor.row || r->actor.scene != r->scene)
        return MARVEL_CAST_UNAVAILABLE;
    SceneObject* o = r->actor.object;
    if (!marvel_live_member(r->scene, o) || o->kind != r->actor.native_kind ||
        o->name != r->actor.row->name || !o->initialized || o->pooled || o->transient)
        return MARVEL_CAST_UNAVAILABLE;
    *target = o;
    return MARVEL_CAST_BOUND;
}
#endif
