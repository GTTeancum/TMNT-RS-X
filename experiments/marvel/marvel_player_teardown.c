#include "marvel_player_teardown.h"

bool marvel_remove_scene_participant(MarvelSceneParticipants *registry, MarvelSceneIdentity participant,
                                     const MarvelPlayerTeardownOps *ops, bool *removed)
{
    if (!registry || !removed || !ops || !ops->remove_current_camera_target ||
        !ops->set_actor_inactive || !ops->call_virtual_removed)
        return false;

    *removed = false;
    if (!marvel_scene_actor_at(registry, participant, 0))
        return true;

    for (unsigned i = 0; i < MARVEL_SCENE_HEROES_PER_SEAT; ++i) {
        const MarvelSceneIdentity actor = marvel_scene_actor_at(registry, participant, i);
        if (!actor)
            break;
        if (!ops->remove_current_camera_target(ops->ctx, actor) ||
            !ops->set_actor_inactive(ops->ctx, actor) ||
            !ops->call_virtual_removed(ops->ctx, actor))
            return false;
    }
    *removed = marvel_scene_unbind_seat(registry, participant);
    return *removed;
}

bool marvel_player_lose_scene_focus(MarvelSceneParticipants *registry, MarvelSceneIdentity actor,
                                    const MarvelPlayerTeardownOps *ops)
{
    if (!registry || !actor || !ops || !ops->clear_actor_focus ||
        !ops->set_actor_inactive || !ops->read_player_info)
        return false;

    if (!ops->clear_actor_focus(ops->ctx, actor) ||
        !ops->set_actor_inactive(ops->ctx, actor))
        return false;
    MarvelSceneIdentity participant = 0;
    if (!ops->read_player_info(ops->ctx, actor, &participant))
        return false;
    if (!participant)
        return true;
    bool removed;
    return marvel_remove_scene_participant(registry, participant, ops, &removed);
}
