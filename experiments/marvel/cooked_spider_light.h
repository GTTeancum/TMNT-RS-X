#ifndef MARVEL_COOKED_SPIDER_LIGHT_H
#define MARVEL_COOKED_SPIDER_LIGHT_H
#include "cooked_attack_list.h"

enum { MARVEL_SPIDER_LIGHT_COUNT=4 };
typedef struct MarvelCookedSpiderLightRefs {
    MarvelCookedBytes actor_template,animation_path;
    MarvelCookedAttackReference light[MARVEL_SPIDER_LIGHT_COUNT];
    MarvelCookedAttackReference special_finisher_field,rising_field;
    /* Only identifies the remaining CharacterInfo data; not validated or
     * consumed by this select-light-only projection. */
    MarvelCookedBytes unparsed_character_tail;
} MarvelCookedSpiderLightRefs;
typedef struct MarvelCookedSpiderLights {
    MarvelCookedSpiderLightRefs authored;
    MarvelCookedAttackRow exact[MARVEL_SPIDER_LIGHT_COUNT];
} MarvelCookedSpiderLights;

/* Walks actual CharacterInfo prefix in order and accepts selected Spider-Man
 * actor/animation references only. Retains the adjacent distinct finisher
 * and rising references; never appends them to the ordinary light list. */
bool marvel_cooked_spider_light_refs(MarvelCookedBytes,MarvelCookedSpiderLightRefs *);
bool marvel_cooked_spider_lights(MarvelCookedBytes character_info,MarvelCookedBytes attack_table,
                                MarvelCookedSpiderLights *);
/* Player.GetStandardAttack(i): rejects negative, clamps to the last entry. */
const MarvelCookedAttackRow *marvel_cooked_spider_standard_attack(const MarvelCookedSpiderLights *,int32_t);
#endif
