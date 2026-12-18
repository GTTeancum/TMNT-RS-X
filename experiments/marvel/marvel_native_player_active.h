#ifndef MARVEL_NATIVE_PLAYER_ACTIVE_H
#define MARVEL_NATIVE_PLAYER_ACTIVE_H

#include "marvel_scene_identity.h"
#include "player.h"

typedef struct {
    void *ctx;
    /* The existing owner/cache/link services; never placeholder success. */
    bool (*reset_body_prediction)(void *, Scene *, Character *);
    bool (*invalidate_rigid_body)(void *, Scene *, Character *);
    bool (*invalidate_game_object)(void *, Scene *, SceneObject *);
    bool (*zero_playfield_collision)(void *, Scene *, Character *);
    bool (*cleanup_linked_children)(void *, Scene *, Character *);
} MarvelNativePlayerActiveOps;

/* Optional Marvel Player Actor2d.Active bridge for stable, admitted real
   native Character bodies. Caller owns profile selection and final seat view.
   A failure after actual native effects is not transactional. */
bool marvel_native_player_set_active(Scene *, const MarvelSceneIdentityOwner *,
                                    MarvelSceneIdentity actor, bool active,
                                    const MarvelNativePlayerActiveOps *);

#endif
