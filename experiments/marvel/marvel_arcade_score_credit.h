#ifndef MARVEL_ARCADE_SCORE_CREDIT_H
#define MARVEL_ARCADE_SCORE_CREDIT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    void *actor;
    bool (*has_current_typed_save)(void *, bool *);
    bool (*read_seat_score)(void *, int32_t *);
    bool (*write_seat_score)(void *, int32_t);
    bool (*is_arcade_mode)(void *, bool *);
    bool (*authored_score_for_continue)(void *, int32_t *);
    bool (*has_actor_authority)(void *, bool *);
    /* Both access the same live GameInfo owner, including the existing
     * Freeplay read/write policy. No raw counter, life or save field here. */
    bool (*read_effective_continues)(void *, int32_t *);
    bool (*write_requested_continues)(void *, int32_t);
    /* Actual symbolic count publication: the acting Player is sender,
     * absolute typed amount, original send/reliable flags true/true. */
    bool (*publish_continues_from_actor)(void *, int32_t);
} MarvelArcadeScoreCreditOps;

/* Narrow opted-in Player.Score setter. Call within existing score ingress
 * with its raw proposed score, not a recomputed or clamped result. A false
 * return denotes unavailable/malformed source input; prior valid writes
 * are not rolled back. Not a Continue, respawn or network receiver. */
bool marvel_arcade_set_score_with_credit(
    const MarvelArcadeScoreCreditOps *, int32_t proposed);

#endif
