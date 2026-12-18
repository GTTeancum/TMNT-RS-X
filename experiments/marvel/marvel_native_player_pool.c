#include "marvel_native_player_pool.h"

void marvel_native_player_project_pool_retention(Player *body, bool authored_base_keep,
                                                  MarvelSceneIdentity actor_player_info)
{
    body->c.obj.keepFromPoolRemoval = authored_base_keep || actor_player_info != 0;
}

bool marvel_native_player_pool_candidate(const ScenePool *pool, MarvelReadPlayerRetirement read_retirement,
                                         void *ctx, Player **out)
{
    if (!pool || !out || !read_retirement || pool->count < 0 || (pool->count && !pool->objects))
        return false;

    Player *oldest = NULL;
    int64_t oldest_time = 0;
    for (int i = 0; i < pool->count; ++i) {
        SceneObject *o = pool->objects[i];
        if (!o || o->kind != OBJ_PLAYER)
            return false;
        if (!o->disposed)
            continue;
        Player *candidate = (Player *)o;
        int64_t disposed_time;
        if (!read_retirement(ctx, candidate, &disposed_time))
            return false;
        if (!oldest || disposed_time < oldest_time) {
            oldest = candidate;
            oldest_time = disposed_time;
        }
    }
    *out = oldest;
    return true;
}
