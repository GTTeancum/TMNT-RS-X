#ifndef MARVEL_BEAM_ATTACK_GEOMETRY_DISPATCH_H
#define MARVEL_BEAM_ATTACK_GEOMETRY_DISPATCH_H

#include "character.h"

#if defined(MARVEL_ENABLE_ADMITTED_BEAM_ATTACK_GEOMETRY)

typedef enum {
    MCI_BEAM_GEOMETRY_NOT_BEAM,  /* positive proof of legacy/non-Beam owner */
    MCI_BEAM_GEOMETRY_EXACT,
    MCI_BEAM_GEOMETRY_BLOCKED    /* known/ambiguous product route not admissible */
} MciBeamGeometryStatus;

typedef enum {
    MCI_BEAM_GEOMETRY_COUNT,
    MCI_BEAM_GEOMETRY_WORLD_BOX
} MciBeamGeometryOp;

typedef struct {
    unsigned count;
    Rect rect;
} MciBeamGeometryReply;

/* Deliberately undefined in default TMNT and in this artifact. Supplies
 * authentic concrete Beam, exact admitted inherited damage/type/depth path,
 * caller-proven 3D scene, true live source poses/fields and lifetime. Only
 * COUNT gives count without doing a box query. WORLD_BOX uses the actual
 * owner's persistent width in existing Beam geometry, never a stack copy;
 * it may return genuine all-zero Rect even with 1 box. The paired provider
 * owns a real mutable Beam field under its lease; never cast away const on
 * this borrowed Character simply to create product state. BLOCKED performs
 * no geometry/persistent state mutation. Actor slot, class enum BASE, current
 * animation ID, or filename alone are insufficient. */
extern MciBeamGeometryStatus mciProductBeamQueryAttackGeometry(
    const Scene *scene, const Character *actor, MciBeamGeometryOp op,
    int box_index, MciBeamGeometryReply *reply);

static inline int collisionAttackBoxCount(const Scene *scene, const Character *c)
{
    if (c->obj.kind != OBJ_PROJECTILE)
        return charAttackBoxCount(c);
    MciBeamGeometryReply reply = {0};
    const MciBeamGeometryStatus status = mciProductBeamQueryAttackGeometry(
        scene, c, MCI_BEAM_GEOMETRY_COUNT, 0, &reply);
    if (status == MCI_BEAM_GEOMETRY_NOT_BEAM)
        return charAttackBoxCount(c);
    return status == MCI_BEAM_GEOMETRY_EXACT && reply.count <= 1u
        ? (int)reply.count : 0;
}

static inline Rect collisionAttackBox(const Scene *scene, const Character *c, int i)
{
    if (c->obj.kind != OBJ_PROJECTILE)
        return charAttackBox(c, i);
    MciBeamGeometryReply reply = {0};
    const MciBeamGeometryStatus status = mciProductBeamQueryAttackGeometry(
        scene, c, MCI_BEAM_GEOMETRY_WORLD_BOX, i, &reply);
    if (status == MCI_BEAM_GEOMETRY_NOT_BEAM)
        return charAttackBox(c, i);
    return status == MCI_BEAM_GEOMETRY_EXACT ? reply.rect : (Rect){0, 0, 0, 0};
}

#else
/* No evaluation of scene arg, no extra query, no layout or execution change. */
#define collisionAttackBoxCount(scene, c) charAttackBoxCount(c)
#define collisionAttackBox(scene, c, i) charAttackBox((c), (i))
#endif

#endif
