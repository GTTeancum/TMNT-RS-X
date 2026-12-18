#ifndef MARVEL_SHIELD_CHARGER_CHOICE_H
#define MARVEL_SHIELD_CHARGER_CHOICE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct MarvelShieldChargerChoiceOps {
    void *ctx;
    /* Authenticate the actual inherited implementation owner and supplied
     * settings occurrence of this actor (signed InternalIndex, category-
     * local). Not a string/class tag test or an AttackStats ordinal. */
    bool (*read_bound_index)(void *,const void *actor,const void *settings,int32_t *);
    /* Actual current source Block state, not pending, animation, shield
     * equipment, previous hit type, or an ordinary native block alias. */
    bool (*read_in_source_block)(void *,const void *actor,bool *);
} MarvelShieldChargerChoiceOps;

/* Exact typed TryGetAttackChoiceModifiers. The original override always
 * admits the modifier stage on success. False below means unavailable
 * binding, not a source modifier rejection; output unchanged. This does
 * not make the overall candidate eligible or start/retry an attack. */
bool marvel_shield_charger_choice_bonus(const MarvelShieldChargerChoiceOps *,
    const void *actor,const void *settings,int32_t *extra_chance);

#endif
