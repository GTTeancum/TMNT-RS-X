/*
 * Marvel first-hit recovery: timing for a forward, unpaused clip.
 * This stops at the end boundary; loop/reverse, clip switching, freeze,
 * frame-event delivery, and game tick scheduling belong to the caller.
 */
#include <stddef.h>
#include <math.h>

enum MarvelFrameStep {
    MARVEL_FRAME_INVALID = -1,
    MARVEL_FRAME_HELD,
    MARVEL_FRAME_ENTERED,
    MARVEL_FRAME_END
};

enum MarvelFrameStep marvel_step_forward(const float *durations, size_t count,
        size_t *frame, float *delay, float dt, float speed)
{
    if (!durations || !frame || !delay || *frame >= count ||
        !isfinite(*delay) || !isfinite(dt) || !isfinite(speed) ||
        dt < 0.0f || speed < 0.0f)
        return MARVEL_FRAME_INVALID;

    float left = *delay - dt * speed;
    if (left >= 1.0e-5f) {
        *delay = left;
        return MARVEL_FRAME_HELD;
    }
    if (*frame == count - 1) {
        *delay = 0.0f;
        return MARVEL_FRAME_END;
    }

    float next = durations[*frame + 1];
    if (!isfinite(next) || next < 0.0f)
        return MARVEL_FRAME_INVALID;
    ++*frame;
    /* The recovered animator takes one step and reloads frame duration;
     * a large tick does not drain more than one frame's time here. */
    *delay = next;
    return MARVEL_FRAME_ENTERED;
}

#ifdef MARVEL_ANIMATION_STEP_TEST
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(x) do { \
    ++checks; \
    if (!(x)) { fprintf(stderr, "Animation step failed at line %d\n", __LINE__); return EXIT_FAILURE; } \
} while (0)

int main(void)
{
    const float durations[] = {0.25f, 0.5f, 0.125f};
    size_t frame = 0;
    float delay = durations[0];
    CHECK(marvel_step_forward(durations, 3, &frame, &delay, 0.125f, 1.0f) == MARVEL_FRAME_HELD);
    CHECK(frame == 0 && delay == 0.125f);
    CHECK(marvel_step_forward(durations, 3, &frame, &delay, 0.0625f, 2.0f) == MARVEL_FRAME_ENTERED);
    CHECK(frame == 1 && delay == 0.5f);
    CHECK(marvel_step_forward(durations, 3, &frame, &delay, 3.0f, 1.0f) == MARVEL_FRAME_ENTERED);
    CHECK(frame == 2 && delay == 0.125f);
    CHECK(marvel_step_forward(durations, 3, &frame, &delay, 0.125f, 1.0f) == MARVEL_FRAME_END);
    CHECK(frame == 2 && delay == 0.0f);

    frame = 0; delay = 1.0e-5f;
    CHECK(marvel_step_forward(durations, 3, &frame, &delay, 0.0f, 1.0f) == MARVEL_FRAME_HELD);
    CHECK(frame == 0);
    delay = 0.5e-5f;
    CHECK(marvel_step_forward(durations, 3, &frame, &delay, 0.0f, 1.0f) == MARVEL_FRAME_ENTERED);
    CHECK(frame == 1 && delay == 0.5f);
    CHECK(marvel_step_forward(durations, 3, &frame, &delay, NAN, 1.0f) == MARVEL_FRAME_INVALID);
    CHECK(marvel_step_forward(durations, 0, &frame, &delay, 0.125f, 1.0f) == MARVEL_FRAME_INVALID);
    CHECK(frame == 1 && delay == 0.5f);
    printf("%u Marvel animation clock checks passed\n", checks);
    return EXIT_SUCCESS;
}
#endif
