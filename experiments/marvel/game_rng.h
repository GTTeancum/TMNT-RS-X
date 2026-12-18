#ifndef MARVEL_GAME_RNG_H
#define MARVEL_GAME_RNG_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Behavior recovered from the owned EXE and its ParisEngine dependency.
 * The caller must provide the actual seed/draw order for parity. This does
 * not replace session entropy or create an independent stream per enemy. */
typedef struct MarvelGameRng {
    uint32_t state[624];
    unsigned next;
} MarvelGameRng;

void marvel_game_rng_seed(MarvelGameRng *r,uint32_t seed);
double marvel_game_rng_sample(MarvelGameRng *r);
/* Exposes the original stream word for effects which consume a mixture of
 * NextDouble and bounded Next. This advances the SAME state as sample. */
bool marvel_game_rng_word(MarvelGameRng *r,uint32_t *word);
/* ParisMath.GetRandom(int,int): ascending, inclusive, including equal
 * endpoints. This is the ordinary non-overflow RandomSource.Next route. */
bool marvel_game_rng_range_i32(MarvelGameRng *r,int32_t first,int32_t last,int32_t *value);
/* Range.GetRandomFloat: orders endpoints and consumes exactly one sample,
 * even for an equal-endpoint range. Caller limits this to finite inputs. */
float marvel_game_rng_range_f32(MarvelGameRng *r,float lower,float upper);
/* Narrow observed enemy selector: ordered effective chances (after filtering).
 * A nonempty valid list consumes one RNG draw, even with one candidate. */
bool marvel_game_rng_attack(MarvelGameRng *r,const int32_t *weights,size_t count,
                            size_t *index);
#endif
