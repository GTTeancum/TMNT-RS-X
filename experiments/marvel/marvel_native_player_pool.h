#ifndef MARVEL_NATIVE_PLAYER_POOL_H
#define MARVEL_NATIVE_PLAYER_POOL_H

#include "marvel_scene_participants.h"
#include "player.h"

/* Invoke at real product PlayerInfo/base-flag writes, with the provider's
   actual values. This changes the native cached predicate, not object life. */
void marvel_native_player_project_pool_retention(Player *body, bool authored_base_keep,
                                                  MarvelSceneIdentity actor_player_info);

/* Select only from the already resolved native pool for the authored template.
   Disposed tick value is the real allocator retirement-clock value, not an
   index, scene tick estimate, or declaration order. */
typedef bool (*MarvelReadPlayerRetirement)(void *ctx, const Player *body, int64_t *disposed_time);

/* Source path: local Base.AddPlayer, empty requested GUID, unrestricted
   index. Success + NULL means full. Does not adopt, initialize or grow. */
bool marvel_native_player_pool_candidate(const ScenePool *, MarvelReadPlayerRetirement, void *ctx, Player **out);

#endif
