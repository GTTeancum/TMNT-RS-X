/*
 * Host-side first-hit candidate filter for a stock Marvel melee fixture.
 * This accepts already transformed boxes and actor depth ranges. It does
 * not produce damage, transforms, hit-once bookkeeping, dodge, or hitstop.
 *
 * cc -std=c99 -Wall -Wextra -Werror -pedantic \
 *    -DMARVEL_COMBAT_OVERLAP_TEST combat_overlap.c -o /tmp/marvel-overlap
 */
#include <stdbool.h>
#include <stdint.h>

typedef struct MarvelCombatBox {
    int32_t x, y, width, height;
    float ground_y;
    float depth_min, depth_max;
    uint32_t mask;
    uint32_t actor;
    bool active;
} MarvelCombatBox;

static bool overlaps_x(MarvelCombatBox a, MarvelCombatBox b)
{
    return a.x < (int64_t)b.x + b.width && b.x < (int64_t)a.x + a.width;
}

bool marvel_combat_overlap(MarvelCombatBox attack, MarvelCombatBox target,
                           bool is_3d)
{
    if (attack.actor == target.actor || !attack.active || !target.active ||
        !(attack.mask & target.mask) ||
        attack.width <= 0 || attack.height <= 0 ||
        target.width <= 0 || target.height <= 0 ||
        !overlaps_x(attack, target))
        return false;

    if (!is_3d)
        return attack.y < (int64_t)target.y + target.height &&
               target.y < (int64_t)attack.y + attack.height;

    /* Paris 3D separates projected screen height (relative to world Y)
     * from overlap in the supplied actor depth ranges. */
    float a_top = attack.ground_y - (float)attack.y;
    float b_top = target.ground_y - (float)target.y;
    return a_top > b_top - (float)target.height &&
           b_top > a_top - (float)attack.height &&
           attack.depth_min < target.depth_max &&
           target.depth_min < attack.depth_max;
}

#ifdef MARVEL_COMBAT_OVERLAP_TEST
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned checks;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        fprintf(stderr, "Combat overlap failed at line %d: %s\n", __LINE__, #cond); \
        return EXIT_FAILURE; \
    } \
} while (0)

int main(void)
{
    /* Synthetic examples; actual frame boxes are supplied by owned data. */
    const MarvelCombatBox atk = {0, -8, 10, 10, 10.0f, -4.0f, 4.0f, 2, 1, true};
    const MarvelCombatBox hurt = {8, -5, 4, 7, 10.0f, 3.0f, 9.0f, 3, 2, true};
    MarvelCombatBox b = hurt;
    CHECK(marvel_combat_overlap(atk, b, true));
    CHECK(marvel_combat_overlap(atk, b, false));
    b.x = 10;
    CHECK(!marvel_combat_overlap(atk, b, true));
    CHECK(!marvel_combat_overlap(atk, b, false));
    b = hurt; b.depth_min = 4.0f;
    CHECK(!marvel_combat_overlap(atk, b, true));
    CHECK(marvel_combat_overlap(atk, b, false));
    b = hurt; b.ground_y = 3.0f;
    CHECK(!marvel_combat_overlap(atk, b, true)); /* Projected heights just touch. */
    b.ground_y = 3.125f;
    CHECK(marvel_combat_overlap(atk, b, true));
    b = hurt; b.y = 2;
    CHECK(!marvel_combat_overlap(atk, b, false));
    b = hurt; b.mask = 1;
    CHECK(!marvel_combat_overlap(atk, b, true));
    b = hurt; b.actor = atk.actor;
    CHECK(!marvel_combat_overlap(atk, b, true));
    b = hurt; b.width = 0;
    CHECK(!marvel_combat_overlap(atk, b, true));
    b = hurt; b.active = false;
    CHECK(!marvel_combat_overlap(atk, b, true));
    b = hurt; b.ground_y = NAN;
    CHECK(!marvel_combat_overlap(atk, b, true));
    b = hurt; b.depth_max = NAN;
    CHECK(!marvel_combat_overlap(atk, b, true));
    b = atk; b.active = false;
    CHECK(!marvel_combat_overlap(b, hurt, true));
    printf("%u Marvel combat overlap checks passed\n", checks);
    return EXIT_SUCCESS;
}
#endif
