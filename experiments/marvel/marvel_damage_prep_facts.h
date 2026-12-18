#ifndef MARVEL_DAMAGE_PREP_FACTS_H
#define MARVEL_DAMAGE_PREP_FACTS_H

#include <stdbool.h>
#include <stdint.h>

/* Neutral authored scalars only. These C structs are not a disk/network
 * representation and carry no scene, runtime actor or asset identities. */
typedef struct MarvelDamagePrepScalars {
    float easy,normal,hard,critical,resist;
    float cosmic_damage_interval;
    int32_t cosmic_damage_additional_hits;
} MarvelDamagePrepScalars;

typedef struct MarvelDamagePrepTypeFacts {
    uint32_t elemental;
    bool can_inflict_cosmic_hold;
} MarvelDamagePrepTypeFacts;

typedef struct MarvelDamagePrepEnemyFacts {
    uint32_t resistance,weakness;
} MarvelDamagePrepEnemyFacts;

#endif
