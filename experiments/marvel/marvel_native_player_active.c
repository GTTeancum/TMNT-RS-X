#include "marvel_native_player_active.h"

bool marvel_native_player_set_active(Scene *scene, const MarvelSceneIdentityOwner *identity,
                                    MarvelSceneIdentity actor, bool active,
                                    const MarvelNativePlayerActiveOps *ops)
{
    if (!scene || !identity || identity->scene != scene || !ops || !ops->invalidate_rigid_body ||
        !ops->invalidate_game_object || !ops->zero_playfield_collision || !ops->cleanup_linked_children ||
        !ops->reset_body_prediction)
        return false;

    SceneObject *object;
    if (!marvel_scene_identity_resolve(identity, actor, &object) || !object ||
        object->kind != OBJ_PLAYER || object->disposed)
        return false;
    Character *body = &((Player *)object)->c;
    if (body->scene != scene)
        return false;

    void *context = ops->ctx;
    if (active && !object->active && !ops->reset_body_prediction(context, scene, body))
        return false;

    /* RigidBody.Enabled: no equality fast path. Deactivation leaves no
       cached collision and releases actual linked children while Enabled is old. */
    if (!ops->invalidate_rigid_body(context, scene, body) ||
        !ops->invalidate_game_object(context, scene, object))
        return false;
    if (!active &&
        (!ops->zero_playfield_collision(context, scene, body) ||
         !ops->cleanup_linked_children(context, scene, body)))
        return false;
    body->bodyEnabled = active;

    /* GameObject2d.Active: distinct base invalidation, then flag commit. */
    if (!ops->invalidate_game_object(context, scene, object))
        return false;
    object->active = active;
    return true;
}
