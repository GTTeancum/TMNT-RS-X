/* Source-backed ordinary enemy range helpers for the neutral fixture.
 * Inputs are projected actor coordinates (X, Y-Z), not raw sprite UVs.
 * These predicates are selection/seek gates, not strike collision tests.
 */
#include <stdbool.h>
#include <math.h>

typedef struct MarvelPoint2 {
    float x, y;
} MarvelPoint2;

static float squared_distance(MarvelPoint2 a, MarvelPoint2 b)
{
    float dx = a.x - b.x, dy = a.y - b.y;
    return dx*dx + dy*dy;
}

/* Tested retail route: straight Attack1, no reach override or extension.
 * Reach values come from caller-owned attack and target settings. */
bool marvel_enemy_straight_attack_range(MarvelPoint2 actor, MarvelPoint2 target,
        MarvelPoint2 seek_point, float attack_reach, float target_reach)
{
    return (fabsf(actor.x - target.x) < attack_reach + target_reach &&
            fabsf(actor.y - target.y) < 12.0f) ||
           squared_distance(actor, seek_point) < 36.0f;
}

bool marvel_enemy_seek_close(MarvelPoint2 actor, MarvelPoint2 seek_point)
{
    return squared_distance(actor, seek_point) < 36.0f;
}

/* This is only the explicit idle in-slot branch. A separate directional
 * branch can also start the attack; caller handles it independently. */
bool marvel_enemy_idle_slot_branch(MarvelPoint2 actor, MarvelPoint2 seek_point,
                                   bool fully_on_screen)
{
    return fully_on_screen && squared_distance(actor, seek_point) <= 36.0f;
}

#ifdef MARVEL_ENEMY_RANGE_TEST
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { fprintf(stderr, "Enemy range failed at line %d\n", __LINE__); return EXIT_FAILURE; } \
} while (0)

int main(void)
{
    const MarvelPoint2 origin = {0,0}, far_slot = {200,100};
    CHECK(marvel_enemy_straight_attack_range(origin, (MarvelPoint2){81,11}, far_slot, 74, 8));
    CHECK(!marvel_enemy_straight_attack_range(origin, (MarvelPoint2){82,11}, far_slot, 74, 8));
    CHECK(!marvel_enemy_straight_attack_range(origin, (MarvelPoint2){81,12}, far_slot, 74, 8));
    CHECK(marvel_enemy_straight_attack_range(origin, (MarvelPoint2){-81,-11}, far_slot, 74, 8));
    CHECK(marvel_enemy_straight_attack_range(origin, far_slot, (MarvelPoint2){4,4}, 74, 8));
    CHECK(!marvel_enemy_straight_attack_range(origin, far_slot, (MarvelPoint2){5,5}, 74, 8));
    CHECK(!marvel_enemy_straight_attack_range(origin, far_slot, (MarvelPoint2){6,0}, 74, 8));
    CHECK(marvel_enemy_seek_close(origin, (MarvelPoint2){4,4}));
    CHECK(!marvel_enemy_seek_close(origin, (MarvelPoint2){6,0}));
    CHECK(marvel_enemy_idle_slot_branch(origin, (MarvelPoint2){6,0}, true));
    CHECK(!marvel_enemy_idle_slot_branch(origin, (MarvelPoint2){6,0}, false));
    CHECK(!marvel_enemy_idle_slot_branch(origin, (MarvelPoint2){6,1}, true));
    printf("%u Marvel enemy range assertions passed\n", checks);
    return EXIT_SUCCESS;
}
#endif
