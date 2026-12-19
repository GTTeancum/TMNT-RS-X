#include "marvel_stage_list_prep.h"

typedef struct {
    MarvelCookedStageRow *rows;
    size_t capacity, used;
} PrepScratch;

static bool collect_stage(void *opaque, size_t ordinal, const MarvelCookedStageRow *row)
{
    PrepScratch *p = opaque;
    if (ordinal != p->used || p->used >= p->capacity)
        return false; /* Existing reader reports REJECTED at this row boundary. */
    p->rows[p->used++] = *row;
    return true;
}

MarvelCookedStageListResult marvel_stage_list_prepare_view(
    MarvelCookedBytes input, MarvelCookedStageRow *scratch, size_t capacity,
    MarvelStageListPrepView *out, MarvelCookedStageListIssue *issue)
{
    if (!out || (!scratch && capacity)) {
        if (issue)
            *issue = (MarvelCookedStageListIssue){0};
        return MARVEL_STAGE_LIST_MALFORMED;
    }

    PrepScratch staging = { .rows = scratch, .capacity = capacity };
    MarvelCookedStageListOps ops = { .ctx = &staging, .stage = collect_stage };
    MarvelCookedStageListResult result = marvel_cooked_stage_list_read(input, &ops, issue);
    if (result == MARVEL_STAGE_LIST_OK) {
        const MarvelStageListPrepView finished = {
            .backing = input, .rows = scratch, .count = staging.used
        };
        *out = finished;
    }
    return result;
}
