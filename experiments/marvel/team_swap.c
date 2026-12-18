/*
 * Marvel two-slot ground-idle tap swap: control and persistent state only.
 * Caller resolves the input buffer, release edge, scene authority, and
 * actor display lifetime. No assist, attack entry, visuals, or network.
 */
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

typedef struct MarvelHeroSlot {
    int32_t hp, energy, ammo;
    float energy_cost_scale;
    bool disabled, used;
    bool actor_present, actor_active;
    float x, y, z;
    bool facing_left;
} MarvelHeroSlot;

typedef struct MarvelTeam {
    MarvelHeroSlot heroes[2];
    unsigned active;
    unsigned hero_limit;
    bool just_swapped;
} MarvelTeam;

/* Process the action buffer before the idle state's release test. */
float marvel_update_swap_buffer(float timer, float dt, float duration,
        bool pressed, bool held, bool scene_frozen, bool cutscene)
{
    if (cutscene)
        return 0.0f;
    if (!scene_frozen)
        timer -= dt;
    if (pressed || (held && timer > 0.0f))
        return duration;
    return timer;
}

enum MarvelSwapResult {
    MARVEL_SWAP_NONE,
    MARVEL_SWAP_REJECTED,
    MARVEL_SWAP_ACCEPTED
};

/* This fixture only accepts two slots and a neutral direction. The caller
 * marks the old actor active until its separate swap-out finishes. */
enum MarvelSwapResult marvel_ground_tap_swap(MarvelTeam *team,
        bool *buffered, bool released, bool cutscene, bool authority,
        bool dropping_in, bool infinite_energy, int32_t swap_cost)
{
    if (team->hero_limit != 2 || !*buffered || !released)
        return MARVEL_SWAP_NONE;
    *buffered = false;

    if (team->active >= 2 || cutscene || team->just_swapped || swap_cost < 0 ||
        (authority && dropping_in))
        return MARVEL_SWAP_REJECTED;
    unsigned next = 1 - team->active;
    MarvelHeroSlot *out = &team->heroes[team->active];
    MarvelHeroSlot *in = &team->heroes[next];
    if (in->disabled || !in->actor_present || in->actor_active ||
        (in->used && in->hp <= 0))
        return MARVEL_SWAP_REJECTED;

    float scaled = (float)swap_cost * out->energy_cost_scale;
    if (!isfinite(scaled) || scaled < 0.0f || (double)scaled > INT32_MAX)
        return MARVEL_SWAP_REJECTED;
    int32_t cost = (int32_t)scaled;
    if (!infinite_energy) {
        if (out->energy < cost)
            return MARVEL_SWAP_REJECTED;
        out->energy -= cost;
    }

    team->active = next;
    team->just_swapped = true;
    in->x = out->x; in->y = out->y; in->z = out->z;
    in->facing_left = out->facing_left;
    in->actor_active = true;
    return MARVEL_SWAP_ACCEPTED;
}

#ifdef MARVEL_TEAM_SWAP_TEST
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { fprintf(stderr, "Team swap failed at line %d\n", __LINE__); return EXIT_FAILURE; } \
} while (0)
int main(void)
{
    MarvelTeam t = {
        {{80, 20, 2, 1.25f, false, true, true, true, 8, 2, 0, true},
         {43, 6, 9, 1.0f, false, true, true, false, 0, 0, 0, false}},
        0, 2, false
    };
    bool buffer = true;
    CHECK(marvel_ground_tap_swap(&t, &buffer, false, false, true, false, false, 7) == MARVEL_SWAP_NONE);
    CHECK(buffer && t.active == 0 && t.heroes[0].energy == 20);
    CHECK(marvel_ground_tap_swap(&t, &buffer, true, true, true, false, false, 7) == MARVEL_SWAP_REJECTED);
    CHECK(!buffer && t.active == 0);
    buffer = true;
    CHECK(marvel_ground_tap_swap(&t, &buffer, true, false, true, true, false, 7) == MARVEL_SWAP_REJECTED);
    CHECK(!buffer && t.heroes[0].energy == 20);
    t.heroes[1].hp = 0; buffer = true;
    CHECK(marvel_ground_tap_swap(&t, &buffer, true, false, true, false, false, 7) == MARVEL_SWAP_REJECTED);
    t.heroes[1].hp = 43; t.heroes[1].disabled = true; buffer = true;
    CHECK(marvel_ground_tap_swap(&t, &buffer, true, false, true, false, false, 7) == MARVEL_SWAP_REJECTED);
    t.heroes[1].disabled = false; buffer = true;
    CHECK(marvel_ground_tap_swap(&t, &buffer, true, false, true, false, false, 17) == MARVEL_SWAP_REJECTED);
    CHECK(t.heroes[0].energy == 20);
    buffer = true;
    CHECK(marvel_ground_tap_swap(&t, &buffer, true, false, true, false, false, 7) == MARVEL_SWAP_ACCEPTED);
    CHECK(!buffer && t.active == 1 && t.just_swapped);
    CHECK(t.heroes[0].energy == 12 && t.heroes[0].hp == 80 && t.heroes[0].ammo == 2);
    CHECK(t.heroes[1].hp == 43 && t.heroes[1].energy == 6 && t.heroes[1].ammo == 9);
    CHECK(t.heroes[1].x == 8 && t.heroes[1].y == 2 && t.heroes[1].facing_left);
    CHECK(t.heroes[0].actor_active && t.heroes[1].actor_active);
    buffer = true;
    CHECK(marvel_ground_tap_swap(&t, &buffer, true, false, true, false, false, 7) == MARVEL_SWAP_REJECTED);
    t.just_swapped = false; buffer = true;
    CHECK(marvel_ground_tap_swap(&t, &buffer, true, false, true, false, true, 7) == MARVEL_SWAP_REJECTED);
    t.heroes[0].actor_active = false; buffer = true;
    CHECK(marvel_ground_tap_swap(&t, &buffer, true, false, true, false, true, 7) == MARVEL_SWAP_ACCEPTED);
    CHECK(t.active == 0 && t.heroes[1].energy == 6 && t.heroes[0].hp == 80);
    CHECK(marvel_update_swap_buffer(0.25f, 0.25f, 1.0f, false, false, false, false) == 0.0f);
    CHECK(marvel_update_swap_buffer(0.25f, 0.5f, 1.0f, false, true, false, false) == -0.25f);
    CHECK(marvel_update_swap_buffer(0.25f, 0.125f, 1.0f, false, true, false, false) == 1.0f);
    CHECK(marvel_update_swap_buffer(0.0f, 0.5f, 1.0f, true, false, false, false) == 1.0f);
    CHECK(marvel_update_swap_buffer(0.25f, 0.5f, 1.0f, false, false, true, false) == 0.25f);
    CHECK(marvel_update_swap_buffer(0.25f, 0.0f, 1.0f, true, true, true, true) == 0.0f);
    printf("%u Marvel team swap checks passed\n", checks);
    return EXIT_SUCCESS;
}
#endif
