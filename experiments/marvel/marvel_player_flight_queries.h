#ifndef MARVEL_PLAYER_FLIGHT_QUERIES_H
#define MARVEL_PLAYER_FLIGHT_QUERIES_H

#include <stdbool.h>

typedef enum MarvelPlayerFlightQuery {
    MARVEL_PLAYER_FLIGHT_QUERY_UNBOUND,
    MARVEL_PLAYER_FLIGHT_QUERY_IS_ON_GROUND,
    MARVEL_PLAYER_FLIGHT_QUERY_CAN_APPLY_GRAVITY_MODIFIER
} MarvelPlayerFlightQuery;

/* Invoke only at matching product Player virtual dispatch. Base answer is
 * Actor2d.IsOnGround or GameObject2d.CanApplyGravityModifier respectively.
 * Do not mount logical ground onto physical body/landing queries.
 * The short-circuit paths intentionally never sample flight. */
static inline bool marvel_player_flight_query(MarvelPlayerFlightQuery query,
    bool base_answer,void *already_registered_player,
    bool (*read_is_flying)(void *,bool *),bool *out)
{
    if(!already_registered_player || !out) return false;
    switch(query) {
    case MARVEL_PLAYER_FLIGHT_QUERY_IS_ON_GROUND:
        if(base_answer) {
            *out=true;
            return true;
        }
        break;
    case MARVEL_PLAYER_FLIGHT_QUERY_CAN_APPLY_GRAVITY_MODIFIER:
        if(!base_answer) {
            *out=false;
            return true;
        }
        break;
    default:
        return false;
    }
    bool flying;
    if(!read_is_flying || !read_is_flying(already_registered_player,&flying))
        return false;
    *out=query==MARVEL_PLAYER_FLIGHT_QUERY_IS_ON_GROUND ? flying : !flying;
    return true;
}

#endif
