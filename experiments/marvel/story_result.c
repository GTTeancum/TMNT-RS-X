/*
 * Original offline model of Story mission-clear record writes.
 * The caller supplies the result already dispatched by the game, and
 * pointers identifying the save objects for the current players. No disk
 * format, networking, unlock predicates, XP or HUD behavior is implemented.
 *
 * Host check: cc -std=c99 -Wall -Wextra -Werror -pedantic \
 *   -DMARVEL_STORY_RESULT_TEST story_result.c -o /tmp/marvel-story-result
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct MarvelStageRecord {
    uint32_t clears;
    int32_t best_score;
    float best_time;
} MarvelStageRecord;

typedef struct MarvelStoryTarget {
    /* The record must belong to the stage being completed. NULL means
     * the caller has not provided storage for that stage. */
    MarvelStageRecord *record;
    uint32_t last_story_stage;
    bool save_disabled;
    bool request_save;
    bool is_local;
    bool network_replica;
    bool master_save_disabled;
} MarvelStoryTarget;

/* This consumes one result, not a stream; upstream owns delivery.
 * HUD passes score zero for this write, not the score shown on results. */
size_t marvel_apply_story_result(MarvelStoryTarget *const *targets,
        size_t count, bool cleared, bool story, bool stage_present,
        uint32_t stage_id, float elapsed)
{
    if (!cleared || !story || !stage_present || !(elapsed > 0.0f))
        return 0;

    size_t changed = 0;
    for (size_t i = 0; i < count; ++i) {
        MarvelStoryTarget *target = targets[i];
        if (!target || !target->record)
            continue;
        size_t seen = 0;
        while (seen < i && targets[seen] != target)
            ++seen;
        if (seen != i)
            continue;

        MarvelStageRecord *record = target->record;
        ++record->clears;
        if (record->best_score < 0)
            record->best_score = 0;
        if (record->best_time == 0.0f || elapsed < record->best_time)
            record->best_time = elapsed;
        target->last_story_stage = stage_id;
        target->save_disabled = false;
        if (target->is_local && !target->network_replica &&
            !target->master_save_disabled)
            target->request_save = true;
        ++changed;
    }
    return changed;
}

#ifdef MARVEL_STORY_RESULT_TEST
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned checks;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        fprintf(stderr, "Story result failed at line %d: %s\n", __LINE__, #cond); \
        return EXIT_FAILURE; \
    } \
} while (0)

int main(void)
{
    MarvelStageRecord a = {0, 0, 0.0f}, b = {3, 100, 25.0f};
    MarvelStoryTarget x = {&a, 0, true, false, true, false, false};
    MarvelStoryTarget y = {&b, 5, true, false, true, false, false};
    MarvelStoryTarget missing = {NULL, 0, true, false, true, false, false};
    MarvelStoryTarget *targets[] = {&x, NULL, &y, &x, &missing, &y};
    const size_t n = sizeof targets / sizeof targets[0];

    CHECK(marvel_apply_story_result(targets, n, false, true, true, 7, 20.0f) == 0);
    CHECK(marvel_apply_story_result(targets, n, true, false, true, 7, 20.0f) == 0);
    CHECK(marvel_apply_story_result(targets, n, true, true, false, 7, 20.0f) == 0);
    CHECK(marvel_apply_story_result(targets, n, true, true, true, 7, 0.0f) == 0);
    CHECK(marvel_apply_story_result(targets, n, true, true, true, 7, -1.0f) == 0);
    CHECK(marvel_apply_story_result(targets, n, true, true, true, 7, NAN) == 0);
    CHECK(a.clears == 0 && b.clears == 3 && x.save_disabled && !x.request_save);
    CHECK(marvel_apply_story_result(NULL, 0, true, true, true, 7, 20.0f) == 0);

    CHECK(marvel_apply_story_result(targets, n, true, true, true, 7, 30.0f) == 2);
    CHECK(a.clears == 1 && a.best_time == 30.0f && a.best_score == 0);
    CHECK(b.clears == 4 && b.best_time == 25.0f && b.best_score == 100);
    CHECK(x.last_story_stage == 7 && y.last_story_stage == 7);
    CHECK(!x.save_disabled && !y.save_disabled && x.request_save && y.request_save);
    CHECK(missing.save_disabled && !missing.request_save);

    x.request_save = y.request_save = false;
    CHECK(marvel_apply_story_result(targets, n, true, true, true, 7, 20.0f) == 2);
    CHECK(a.clears == 2 && a.best_time == 20.0f);
    CHECK(b.clears == 5 && b.best_time == 20.0f && b.best_score == 100);
    CHECK(x.request_save && y.request_save);

    MarvelStageRecord c = {0, 0, 0.0f}, d = {0, 0, 0.0f}, e = {0, 0, 0.0f};
    MarvelStoryTarget remote = {&c, 0, false, false, false, false, false};
    MarvelStoryTarget replica = {&d, 0, false, false, true, true, false};
    MarvelStoryTarget master_off = {&e, 0, false, false, true, false, true};
    MarvelStoryTarget *blocked[] = {&remote, &replica, &master_off};
    CHECK(marvel_apply_story_result(blocked, 3, true, true, true, 7, 18.0f) == 3);
    CHECK(c.clears == 1 && !remote.request_save);
    CHECK(d.clears == 1 && !replica.request_save);
    CHECK(e.clears == 1 && !master_off.request_save);

    puts("Marvel Story result checks passed");
    printf("%u assertions\n", checks);
    return EXIT_SUCCESS;
}
#endif
