#ifndef MARVEL_OPENING_HUD_RNG_BRIDGE_H
#define MARVEL_OPENING_HUD_RNG_BRIDGE_H
#include "game_rng.h"
#include "opening_hud_receipts.h"

static inline bool marvel_hud_take_shared_word(void *rng,uint32_t *out)
{
    return marvel_game_rng_word(rng,out);
}

/* Call from the actual victim's local #33 receipt inside the synchronous
 * attack dispatch; do not resubmit when the number is rendered. */
static inline MhdAdd marvel_hud_add_live_result33(MhdDamageDisplay *display,
                                                    const MhdReceipt *receipt,MarvelGameRng *game_random)
{
    return mhd_add_result33(display,receipt,marvel_hud_take_shared_word,game_random);
}
#endif
