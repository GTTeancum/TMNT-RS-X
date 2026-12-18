/*
 * Bounded recovery of neutral one-dimensional ground walking.
 * Caller supplies authored per-hero speed/acceleration, a normalized
 * horizontal direction, position, and current velocity. No stage collision,
 * sprint, vehicle, special move, or platform input handling lives here.
 */
#include <stdbool.h>
#include <math.h>

typedef struct MarvelWalk1D {
    float x, velocity;
} MarvelWalk1D;

bool marvel_walk_step(MarvelWalk1D *state, int direction, float speed,
                      float acceleration, float dt)
{
    if (!state || direction < -1 || direction > 1 ||
        !isfinite(state->x) || !isfinite(state->velocity) ||
        !isfinite(speed) || !isfinite(acceleration) || !isfinite(dt) ||
        speed < 0.0f || acceleration < 0.0f || dt < 0.0f)
        return false;

    float target = (float)direction * speed;
    float max_change = acceleration * dt;
    float v = state->velocity;
    if (v < target) {
        v += max_change;
        if (v > target) v = target;
    } else if (v > target) {
        v -= max_change;
        if (v < target) v = target;
    }
    float x = state->x + v * dt;
    if (!isfinite(x))
        return false;
    state->velocity = v;
    state->x = x;
    return true;
}

#ifdef MARVEL_GROUND_WALK_TEST
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { fprintf(stderr, "Ground walk failed at line %d\n", __LINE__); return EXIT_FAILURE; } \
} while (0)
int main(void)
{
    /* Exactly representable synthetic values. Owned speed/acceleration are
     * read by the replay fixture, not copied into this model. */
    MarvelWalk1D a = {10.0f, 0.0f};
    CHECK(marvel_walk_step(&a, 1, 8, 16, 0.25f));
    CHECK(a.velocity == 4.0f && a.x == 11.0f);
    CHECK(marvel_walk_step(&a, 1, 8, 16, 0.25f));
    CHECK(a.velocity == 8.0f && a.x == 13.0f);
    CHECK(marvel_walk_step(&a, 1, 8, 16, 0.25f));
    CHECK(a.velocity == 8.0f && a.x == 15.0f);
    CHECK(marvel_walk_step(&a, 0, 8, 16, 0.25f));
    CHECK(a.velocity == 4.0f && a.x == 16.0f);
    CHECK(marvel_walk_step(&a, 0, 8, 16, 0.5f));
    CHECK(a.velocity == 0.0f && a.x == 16.0f);
    CHECK(marvel_walk_step(&a, -1, 8, 16, 1.0f));
    CHECK(a.velocity == -8.0f && a.x == 8.0f);
    CHECK(marvel_walk_step(&a, 1, 8, 16, 0.25f));
    CHECK(a.velocity == -4.0f && a.x == 7.0f);
    CHECK(marvel_walk_step(&a, 1, 8, 16, 0.0f));
    CHECK(a.velocity == -4.0f && a.x == 7.0f);
    CHECK(!marvel_walk_step(&a, 2, 8, 16, 1.0f));
    CHECK(!marvel_walk_step(&a, 1, 8, NAN, 1.0f));
    CHECK(a.velocity == -4.0f && a.x == 7.0f);
    printf("%u Marvel ground walk assertions passed\n", checks);
    return EXIT_SUCCESS;
}
#endif
