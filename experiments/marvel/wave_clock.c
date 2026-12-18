/*
 * Original host-side model of the retail camera-block decision order.
 * The caller owns FSM transitions, intro/normal wave selection, object
 * cleanup, camera geometry, and network messages. These helpers only
 * handle the timer and readiness decisions for the stock play path.
 *
 * Tests: cc -std=c99 -Wall -Wextra -Werror -pedantic \
 *     -DMARVEL_WAVE_CLOCK_TEST wave_clock.c -o /tmp/marvel-clock
 */
#include <stdbool.h>

enum MarvelActivation {
    MARVEL_ACTIVATION_WAIT,
    MARVEL_ACTIVATION_MANUAL_ACTIVE,
    MARVEL_ACTIVATION_TRY_START
};

/* Call on the activating tick, not the entry callback. A positive start
 * timer always consumes this tick, even when it reaches zero. */
enum MarvelActivation marvel_activation_tick(float *timer, float dt,
        bool authority, bool manual, bool has_camera, bool camera_gate)
{
    if (!authority)
        return MARVEL_ACTIVATION_WAIT;
    if (manual)
        return MARVEL_ACTIVATION_MANUAL_ACTIVE;
    if (!has_camera)
        return MARVEL_ACTIVATION_WAIT;
    if (*timer > 0.0f) {
        *timer -= dt;
        return MARVEL_ACTIVATION_WAIT;
    }
    return camera_gate ? MARVEL_ACTIVATION_TRY_START : MARVEL_ACTIVATION_WAIT;
}

typedef struct MarvelActiveWave {
    bool has_current;
    bool has_next;
    bool force_delay;
    int blockers;
    int authored_threshold;
    float authored_delay;
} MarvelActiveWave;

/* True means the stock path may complete the current wave and attempt
 * another. It does not mean an actor spawned or the block was released. */
bool marvel_active_tick(float *timer, float dt, bool authority, bool manual,
        bool current_camera_block, MarvelActiveWave wave)
{
    *timer -= dt; /* Counts down even when this caller cannot advance. */
    if (!authority || manual || !current_camera_block)
        return false;
    if (!wave.has_current)
        return true;

    int limit = wave.has_next ? wave.authored_threshold : 0;
    bool cleared = wave.blockers <= limit && !wave.force_delay;
    bool timed_out = wave.authored_delay > 0.0f && *timer <= 0.0f;
    return cleared || timed_out;
}

#ifdef MARVEL_WAVE_CLOCK_TEST
#include <stdio.h>
#include <stdlib.h>

static unsigned checks;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        fprintf(stderr, "Wave clock failed at line %d: %s\n", __LINE__, #cond); \
        return EXIT_FAILURE; \
    } \
} while (0)

int main(void)
{
    float t = 0.25f;
    CHECK(marvel_activation_tick(&t, 0.25f, false, true, true, true) == MARVEL_ACTIVATION_WAIT);
    CHECK(t == 0.25f);
    CHECK(marvel_activation_tick(&t, 0.25f, true, true, false, false) == MARVEL_ACTIVATION_MANUAL_ACTIVE);
    CHECK(t == 0.25f);
    CHECK(marvel_activation_tick(&t, 0.25f, true, false, false, true) == MARVEL_ACTIVATION_WAIT);
    CHECK(t == 0.25f);
    CHECK(marvel_activation_tick(&t, 0.25f, true, false, true, true) == MARVEL_ACTIVATION_WAIT);
    CHECK(t == 0.0f);
    CHECK(marvel_activation_tick(&t, 0.25f, true, false, true, false) == MARVEL_ACTIVATION_WAIT);
    CHECK(marvel_activation_tick(&t, 0.25f, true, false, true, true) == MARVEL_ACTIVATION_TRY_START);
    t = 0.125f;
    CHECK(marvel_activation_tick(&t, 0.25f, true, false, true, true) == MARVEL_ACTIVATION_WAIT);
    CHECK(t == -0.125f);

    MarvelActiveWave w = {true, true, false, 2, 2, 0.25f};
    t = 0.25f;
    CHECK(marvel_active_tick(&t, 0.125f, true, false, true, w));
    CHECK(t == 0.125f); /* An ordinary delay is not a minimum wait. */
    w.force_delay = true;
    CHECK(!marvel_active_tick(&t, 0.0f, true, false, true, w));
    CHECK(marvel_active_tick(&t, 0.125f, true, false, true, w));
    CHECK(t == 0.0f); /* Active can progress on the very tick it reaches zero. */
    w.has_next = false;
    w.force_delay = false;
    t = 0.25f;
    CHECK(!marvel_active_tick(&t, 0.0f, true, false, true, w)); /* Final ignores threshold. */
    CHECK(marvel_active_tick(&t, 0.25f, true, false, true, w)); /* Timeout still applies. */
    w.authored_delay = 0.0f;
    CHECK(!marvel_active_tick(&t, 0.125f, true, false, true, w));
    CHECK(t == -0.125f);
    w.blockers = 0;
    CHECK(marvel_active_tick(&t, 0.0f, true, false, true, w));
    w.has_current = false;
    t = 1.0f;
    CHECK(!marvel_active_tick(&t, 0.25f, false, false, true, w));
    CHECK(!marvel_active_tick(&t, 0.25f, true, true, true, w));
    CHECK(!marvel_active_tick(&t, 0.25f, true, false, false, w));
    CHECK(t == 0.25f);
    CHECK(marvel_active_tick(&t, 0.25f, true, false, true, w));
    CHECK(t == 0.0f);
    printf("%u Marvel wave clock checks passed\n", checks);
    return EXIT_SUCCESS;
}
#endif
