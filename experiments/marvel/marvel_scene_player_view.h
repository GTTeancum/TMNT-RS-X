#ifndef MARVEL_SCENE_PLAYER_VIEW_H
#define MARVEL_SCENE_PLAYER_VIEW_H
#include "marvel_scene_identity.h"

typedef struct MarvelScenePlayerView {
    const MarvelSceneParticipants *seats;
    const MarvelSceneIdentityOwner *identity;
    void *ctx;
    MarvelSceneReadPlayerFlag read_player_flag;
    bool selected_marvel_profile;
} MarvelScenePlayerView;

/* Only for existing seat-count/presentation paths. Do not use this
 * projection for all-body homing, collision or focus/pause iteration. */
bool marvel_scene_publish_seat_view(Scene *,const MarvelScenePlayerView *);
/* The explicit all-body path is never filtered to the representative.
 * Call at the existing native consumer and then apply its own filters. */
bool marvel_scene_borrow_body(const MarvelScenePlayerView *,unsigned,SceneObject **,MarvelSceneBinding *);
#endif
