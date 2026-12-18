#ifndef MARVEL_PLAYER_TEARDOWN_H
#define MARVEL_PLAYER_TEARDOWN_H

#include "marvel_scene_participants.h"

typedef struct {
    void *ctx;
    /* Real current camera target removal; success/no-op when camera absent. */
    bool (*remove_current_camera_target)(void *, MarvelSceneIdentity actor);
    /* Actor2d virtual Active setter, not a naked flag or Player.Deactivate. */
    bool (*set_actor_inactive)(void *, MarvelSceneIdentity actor);
    bool (*call_virtual_removed)(void *, MarvelSceneIdentity actor);
    /* ParisObject.LoseFocus, not Scene2d.LoseFocus traversal. */
    bool (*clear_actor_focus)(void *, MarvelSceneIdentity actor);
    /* Real actor PlayerInfo after deactivation, not the evictable scene row. */
    bool (*read_player_info)(void *, MarvelSceneIdentity actor, MarvelSceneIdentity *participant);
} MarvelPlayerTeardownOps;

/* Success may mean no registered seat (then removed=false).
   An error after native effects is not reversible and is not safe to retry. */
bool marvel_remove_scene_participant(MarvelSceneParticipants *, MarvelSceneIdentity participant,
                                     const MarvelPlayerTeardownOps *, bool *removed);
/* Called per real Player actor from the existing reverse room focus traversal. */
bool marvel_player_lose_scene_focus(MarvelSceneParticipants *, MarvelSceneIdentity actor,
                                    const MarvelPlayerTeardownOps *);

#endif
