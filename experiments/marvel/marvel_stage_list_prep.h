#ifndef MARVEL_STAGE_LIST_PREP_H
#define MARVEL_STAGE_LIST_PREP_H

#include "cooked_stage_list.h"

typedef struct {
    MarvelCookedBytes backing;          /* Borrow only; not a source of ownership. */
    const MarvelCookedStageRow *rows;    /* Borrow caller's finished staging array. */
    size_t count;
} MarvelStageListPrepView;

/* All source rows, same order and borrowed slices, after exact reader EOF.
 * Zero capacity is valid only for a valid empty catalog. On failure out
 * remains unchanged; scratch may have partial rows and must be discarded.
 * Neither scratch nor out may overlap the input or any published view. */
MarvelCookedStageListResult marvel_stage_list_prepare_view(
    MarvelCookedBytes input, MarvelCookedStageRow *scratch, size_t capacity,
    MarvelStageListPrepView *out, MarvelCookedStageListIssue *issue);

#endif
