#ifndef MARVEL_DEATH_FLASH_POLICY_H
#define MARVEL_DEATH_FLASH_POLICY_H
#include "tintedflash.h"
#include <stddef.h>
#include <limits.h>
#include <string.h>

/* Source arrays and new destination are disjoint; canonical object/storage
 * remain retained for all actors using the profile. */
static inline bool marvel_death_flash_append(FlashAnim *out,uint8_t (*dst)[4],size_t cap,
    const FlashAnim *smooth,const FlashAnim *dim)
{
    if (!out||!dst||!smooth||!dim||out==smooth||out==dim||
        smooth->mode!=FLASH_MODE_ALPHA_BLEND||dim->mode!=FLASH_MODE_ALPHA_BLEND||
        smooth->delay!=.01f||dim->delay!=.01f||smooth->count<0||dim->count<0||
        (smooth->count&&!smooth->colors)||(dim->count&&!dim->colors)) return false;
    const size_t a=(size_t)smooth->count,b=(size_t)dim->count;
    if (a>cap||b>cap-a||!(a+b)||a+b>(size_t)INT_MAX) return false;
    if (a) memcpy(dst,smooth->colors,a*sizeof dst[0]);
    if (b) memcpy(dst+a,dim->colors,b*sizeof dst[0]);
    *out=(FlashAnim){.delay=.01f,.mode=FLASH_MODE_ALPHA_BLEND,.count=(int)(a+b),.colors=dst};
    return true;
}
/* Stable retail typed-owner identity is full width, not an Xbox pointer.
 * owner_generation is caller supplied; the callback verifies that the object
 * still matches this token before forwarding through its real Character owner. */
typedef struct { uint64_t cooked_id; uint32_t owner_generation; } MarvelFlashOwnerKey;
typedef bool (*MarvelForceNativeFlash)(void *,MarvelFlashOwnerKey,const FlashAnim *,uint8_t);
static inline bool marvel_enemy_death_visual_at_native_tick(
    void *actual_character,MarvelFlashOwnerKey key,const TintedFlash *live_flash,const FlashAnim *canonical,
    bool actual_dead,bool actual_virtual_darken,MarvelForceNativeFlash native_force)
{
    if (!actual_character||!live_flash) return false;
    if (!actual_dead||!actual_virtual_darken) return true;
    if (!canonical||!canonical->colors||canonical->count<=0||!native_force) return false;
    return live_flash->anim==canonical||
        native_force(actual_character,key,canonical,FLASH_HOLD_ON_LAST_FRAME);
}
#endif
