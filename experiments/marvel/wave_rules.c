/*
 * Marvel recovery experiment: portable encounter selector.
 * Scope: retail camera-block tier resolution and normal-wave selection only.
 * Intro playback, enemy thresholds, spawns and timers belong to the caller.
 *
 * Host checks:
 *   cc -std=c99 -Wall -Wextra -Werror -pedantic -DMARVEL_WAVE_RULES_TEST \
 *      wave_rules.c -o /tmp/marvel-wave-rules && /tmp/marvel-wave-rules
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum MarvelWaveTier {
    MARVEL_WAVE_SOLO = 1,
    MARVEL_WAVE_PAIR = 2,
    MARVEL_WAVE_FULL = 4
};

typedef struct MarvelWaveRule {
    uint32_t available_tiers;
    bool start_active;
    bool disabled;
} MarvelWaveRule;

/* custom_selection uses the retail option values 1–3; absent or
 * out-of-range selections fall through to the player-count rule. */
enum MarvelWaveTier marvel_wave_tier(unsigned players, unsigned max_players,
                                     bool custom_active, int custom_selection)
{
    if (custom_active) {
        switch (custom_selection) {
        case 1: return MARVEL_WAVE_SOLO;
        case 2: return MARVEL_WAVE_PAIR;
        case 3: return MARVEL_WAVE_FULL;
        default: break;
        }
    }
    if (players > max_players)
        players = max_players;
    if (players <= 1)
        return MARVEL_WAVE_SOLO;
    if (players <= 3)
        return MARVEL_WAVE_PAIR;
    return MARVEL_WAVE_FULL;
}

/* Pass first_unvisited=0 for initial selection, or last_index+1 after a
 * wave. Return count for an exhausted list. No wave means no dereference. */
size_t marvel_find_wave(const MarvelWaveRule *rules, size_t count,
                        size_t first_unvisited, enum MarvelWaveTier tier)
{
    if (!rules || first_unvisited >= count)
        return count;
    for (size_t i = first_unvisited; i < count; ++i) {
        const MarvelWaveRule *rule = &rules[i];
        if (!rule->disabled &&
            ((rule->available_tiers & (uint32_t)tier) || rule->start_active))
            return i;
    }
    return count;
}

#ifdef MARVEL_WAVE_RULES_TEST
#include <stdio.h>
#include <stdlib.h>

static unsigned checks;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        fprintf(stderr, "Wave check failed at line %d: %s\n", __LINE__, #cond); \
        return EXIT_FAILURE; \
    } \
} while (0)

int main(void)
{
    const enum MarvelWaveTier tiers[] = {
        MARVEL_WAVE_SOLO, MARVEL_WAVE_PAIR, MARVEL_WAVE_FULL
    };
    /* Independent lists of admitted masks for one, two–three, and four seats. */
    const uint8_t expected_masks[] = {0xaa, 0xcc, 0xf0};
    const enum MarvelWaveTier expected_players[] = {
        MARVEL_WAVE_SOLO, MARVEL_WAVE_SOLO, MARVEL_WAVE_PAIR,
        MARVEL_WAVE_PAIR, MARVEL_WAVE_FULL
    };
    for (unsigned slot = 0; slot <= 4; ++slot)
        CHECK(marvel_wave_tier(slot, 4, false, 0) == expected_players[slot]);
    CHECK(marvel_wave_tier(8, 1, false, 0) == MARVEL_WAVE_SOLO);
    CHECK(marvel_wave_tier(4, 3, false, 0) == MARVEL_WAVE_PAIR);
    CHECK(marvel_wave_tier(1, 4, true, -1) == MARVEL_WAVE_SOLO);
    CHECK(marvel_wave_tier(2, 4, true, 4) == MARVEL_WAVE_PAIR);
    CHECK(marvel_wave_tier(2, 4, false, 3) == MARVEL_WAVE_PAIR);
    for (unsigned tier = 0; tier < 3; ++tier) {
        CHECK(marvel_wave_tier(1, 4, true, (int)tier + 1) == tiers[tier]);
        for (unsigned mask = 0; mask < 8; ++mask) {
            MarvelWaveRule rule = {mask, false, false};
            size_t expected = (expected_masks[tier] & (1u << mask)) ? 0 : 1;
            CHECK(marvel_find_wave(&rule, 1, 0, tiers[tier]) == expected);
            rule.start_active = true;
            CHECK(marvel_find_wave(&rule, 1, 0, tiers[tier]) == 0);
            rule.disabled = true;
            CHECK(marvel_find_wave(&rule, 1, 0, tiers[tier]) == 1);
            rule.start_active = false;
            CHECK(marvel_find_wave(&rule, 1, 0, tiers[tier]) == 1);
        }
    }

    const MarvelWaveRule timeline[] = {
        {7, true, true}, {2, false, false}, {0, true, false},
        {4, false, false}, {7, false, false}
    };
    CHECK(marvel_find_wave(timeline, 5, 0, MARVEL_WAVE_SOLO) == 2);
    CHECK(marvel_find_wave(timeline, 5, 0, MARVEL_WAVE_PAIR) == 1);
    CHECK(marvel_find_wave(timeline, 5, 2, MARVEL_WAVE_PAIR) == 2);
    CHECK(marvel_find_wave(timeline, 5, 3, MARVEL_WAVE_FULL) == 3);
    CHECK(marvel_find_wave(timeline, 5, 4, MARVEL_WAVE_FULL) == 4);
    CHECK(marvel_find_wave(timeline, 5, 5, MARVEL_WAVE_FULL) == 5);
    CHECK(marvel_find_wave(timeline, 5, SIZE_MAX, MARVEL_WAVE_FULL) == 5);
    CHECK(marvel_find_wave(NULL, 0, 0, MARVEL_WAVE_FULL) == 0);
    printf("%u Marvel wave checks passed\n", checks);
    return EXIT_SUCCESS;
}
#endif
