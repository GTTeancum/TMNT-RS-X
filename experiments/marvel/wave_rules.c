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

/* The serialized row has no Disabled bit. Rebuild that transient state
 * on authority; non-authority keeps the state supplied by its caller. */
void marvel_reset_wave_rules(MarvelWaveRule *rules, size_t count,
                             enum MarvelWaveTier tier, bool authority)
{
    if (!authority)
        return;
    for (size_t i = 0; i < count; ++i) {
        rules[i].disabled = rules[i].start_active &&
                            !(rules[i].available_tiers & (uint32_t)tier);
    }
}

enum MarvelWaveKind {
    MARVEL_WAVE_NONE,
    MARVEL_WAVE_INTRO,
    MARVEL_WAVE_NORMAL
};

typedef struct MarvelWaveCursor {
    size_t next_normal; /* Zero before any normal wave has been selected. */
    bool has_intro;     /* Separate scene object, never inferred from names. */
    bool intro_played;
} MarvelWaveCursor;

/* Resolve one start attempt. The optional intro does not consume a
 * normal record. Use MARVEL_WAVE_NONE to dispatch Done outside this module. */
enum MarvelWaveKind marvel_start_wave(MarvelWaveCursor *cursor,
        const MarvelWaveRule *rules, size_t count, enum MarvelWaveTier tier,
        size_t *normal_index)
{
    *normal_index = count;
    if (cursor->has_intro && !cursor->intro_played)
        return MARVEL_WAVE_INTRO;
    size_t i = marvel_find_wave(rules, count, cursor->next_normal, tier);
    if (i == count) {
        cursor->next_normal = count;
        return MARVEL_WAVE_NONE;
    }
    cursor->next_normal = i + 1;
    *normal_index = i;
    return MARVEL_WAVE_NORMAL;
}

/* Dispatch one completion. Rendering, member cleanup, network state and
 * the decision of when to complete remain with the scene caller. */
enum MarvelWaveKind marvel_complete_wave(MarvelWaveCursor *cursor,
        enum MarvelWaveKind completed, const MarvelWaveRule *rules,
        size_t count, enum MarvelWaveTier tier, size_t *normal_index)
{
    if (completed == MARVEL_WAVE_INTRO)
        cursor->intro_played = true;
    return marvel_start_wave(cursor, rules, count, tier, normal_index);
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
    MarvelWaveRule reset[] = {
        {1, true, false}, {2, true, true}, {2, false, true},
        {1, false, true}
    };
    marvel_reset_wave_rules(reset, 4, MARVEL_WAVE_PAIR, false);
    CHECK(!reset[0].disabled && reset[1].disabled && reset[2].disabled && reset[3].disabled);
    marvel_reset_wave_rules(reset, 4, MARVEL_WAVE_PAIR, true);
    CHECK(reset[0].disabled && !reset[1].disabled && !reset[2].disabled && !reset[3].disabled);
    CHECK(marvel_find_wave(reset, 4, 0, MARVEL_WAVE_PAIR) == 1);
    marvel_reset_wave_rules(reset, 4, MARVEL_WAVE_SOLO, true);
    CHECK(!reset[0].disabled && reset[1].disabled && !reset[2].disabled && !reset[3].disabled);

    size_t row;
    MarvelWaveCursor separate_intro = {0, true, false};
    CHECK(marvel_start_wave(&separate_intro, timeline, 5, MARVEL_WAVE_PAIR, &row) == MARVEL_WAVE_INTRO);
    CHECK(row == 5 && separate_intro.next_normal == 0);
    CHECK(marvel_complete_wave(&separate_intro, MARVEL_WAVE_INTRO, timeline, 5,
                               MARVEL_WAVE_PAIR, &row) == MARVEL_WAVE_NORMAL);
    CHECK(separate_intro.intro_played && row == 1);
    CHECK(marvel_complete_wave(&separate_intro, MARVEL_WAVE_NORMAL, timeline, 5,
                               MARVEL_WAVE_PAIR, &row) == MARVEL_WAVE_NORMAL && row == 2);
    CHECK(marvel_complete_wave(&separate_intro, MARVEL_WAVE_NORMAL, timeline, 5,
                               MARVEL_WAVE_PAIR, &row) == MARVEL_WAVE_NORMAL && row == 4);
    CHECK(marvel_complete_wave(&separate_intro, MARVEL_WAVE_NORMAL, timeline, 5,
                               MARVEL_WAVE_PAIR, &row) == MARVEL_WAVE_NONE && row == 5);
    MarvelWaveCursor ordinary = {0, false, false};
    CHECK(marvel_start_wave(&ordinary, timeline, 5, MARVEL_WAVE_SOLO, &row) == MARVEL_WAVE_NORMAL);
    CHECK(row == 2 && !ordinary.intro_played);
    MarvelWaveCursor intro_only = {0, true, false};
    CHECK(marvel_start_wave(&intro_only, NULL, 0, MARVEL_WAVE_SOLO, &row) == MARVEL_WAVE_INTRO);
    CHECK(marvel_complete_wave(&intro_only, MARVEL_WAVE_INTRO, NULL, 0,
                               MARVEL_WAVE_SOLO, &row) == MARVEL_WAVE_NONE);

    printf("%u Marvel wave checks passed\n", checks);
    return EXIT_SUCCESS;
}
#endif
