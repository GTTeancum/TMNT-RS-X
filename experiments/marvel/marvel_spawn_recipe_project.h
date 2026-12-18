#ifndef MARVEL_SPAWN_RECIPE_PROJECT_H
#define MARVEL_SPAWN_RECIPE_PROJECT_H

/* PREP ONLY. Consumers needing the records include marvel_extension_records.h. */
#include "cooked_stage01_actions.h"
#include "marvel_extension_project.h"

typedef struct MarvelExtRecipeBuffers {
    MarvelExtSpawnRecipeIndex *recipes;
    size_t recipe_capacity;
    MarvelExtSpawnAction *actions;
    size_t action_capacity;
    MarvelExtSpawnColorStep *steps;
    size_t step_capacity;
} MarvelExtRecipeBuffers;

typedef struct MarvelExtRecipeCounts {
    uint32_t recipes, actions, steps;
} MarvelExtRecipeCounts;

typedef enum MarvelExtRecipeProjectStatus {
    MARVEL_EXT_RECIPE_OK, MARVEL_EXT_RECIPE_INVALID_INPUT, MARVEL_EXT_RECIPE_WIRE_ERROR,
    MARVEL_EXT_RECIPE_NO_CAPACITY, MARVEL_EXT_RECIPE_BAD_CALLBACK_ORDER,
    MARVEL_EXT_RECIPE_UNKNOWN_DECODED_KIND, MARVEL_EXT_RECIPE_TEXT_REJECTED
} MarvelExtRecipeProjectStatus;

typedef struct MarvelExtRecipeProjectIssue {
    /* Exact upstream reason, byte cursor and borrowed unsupported tag. */
    MarvelCookedActionResult wire_status;
    MarvelCookedActionIssue wire_issue;
    size_t recipe,action,step; /* SIZE_MAX means not applicable/observed yet */
    int64_t decoded_kind; /* -1 when no decoded action was delivered */
} MarvelExtRecipeProjectIssue;

/* Pure content prep: bounded arrays are caller-owned provisional storage.
 * On failure discard every array/text change; counts are committed only
 * when successful. No handler bind, marker dedupe, or branch execution. */
MarvelExtRecipeProjectStatus marvel_project_spawn_recipes(MarvelCookedBytes,
    const MarvelExtRecipeBuffers *,MarvelExtIntern,void *,MarvelExtRecipeCounts *,
    MarvelExtRecipeProjectIssue *);

#endif
