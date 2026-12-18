#ifndef MARVEL_OPENING_HITFX_RNG_BRIDGE_H
#define MARVEL_OPENING_HITFX_RNG_BRIDGE_H
#include "game_rng.h"
#include "opening_light_emitter_rng.h"

typedef struct MarvelStockEffectRng {
    MarvelGameRng *game_random; /* Live scene's shared ParisMath stream */
    MlfPrepareStockParticle spawn_prepared;
    void *effect_world;
} MarvelStockEffectRng;

static inline bool marvel_hitfx_overlap_next(void *state,int32_t lo,int32_t hi,int32_t *out)
{
    MarvelStockEffectRng *s=state;
    return s&&marvel_game_rng_range_i32(s->game_random,lo,hi,out);
}

static inline bool marvel_hitfx_emitter_next(void *state,unsigned entry,MlfDrawSite site,
                                             unsigned sphere_attempt,uint32_t *out)
{
    MarvelStockEffectRng *s=state;
    (void)entry; (void)site; (void)sphere_attempt;
    return s&&marvel_game_rng_word(s->game_random,out);
}

static inline bool marvel_hitfx_spawn_prepared(void *state,const MlfPreparedParticle *particle)
{
    MarvelStockEffectRng *s=state;
    return s&&s->spawn_prepared&&s->spawn_prepared(s->effect_world,particle);
}

static inline bool marvel_hitfx_tick_with_shared_rng(MlfEmitter *emitter,const MlfLive *live,
                                                   float dt,MarvelStockEffectRng *state)
{
    if (!state||!state->game_random||!state->spawn_prepared) return false;
    return mlf_tick(emitter,live,dt,marvel_hitfx_emitter_next,marvel_hitfx_spawn_prepared,state);
}
#endif
