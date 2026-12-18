#ifndef MARVEL_NATIVE_SPAWN_BINDING_H
#define MARVEL_NATIVE_SPAWN_BINDING_H

#include "marvel_native_spawn_ops.h"

typedef struct MarvelSpawnRecipeView {
    const MarvelExtSpawnAction *actions;
    MarvelSpawnTextView text_pool;
    size_t count;
    bool found; /* successful native lookup may yield null */
} MarvelSpawnRecipeView;

typedef bool (*MarvelSpawnRecipeLookup)(void *,MarvelExtId,MarvelSpawnRecipeView *);

typedef struct MarvelSpawnRecipeCatalog {
    const MarvelExtSpawnRecipeIndex *recipes;
    const MarvelExtSpawnAction *actions;
    size_t recipe_count,action_count;
    MarvelSpawnTextView text_pool;
} MarvelSpawnRecipeCatalog;

/* Native source uses the first authored matching GUID, including when
 * that recipe has no action rows. A missing selected catalog is an error,
 * while a missing GUID in a present catalog remains a valid null lookup. */
bool marvel_spawn_catalog_lookup(void *,MarvelExtId,MarvelSpawnRecipeView *);

typedef struct MarvelSpawnInstalledProgram {
    const MarvelNativeSpawnOp *ops;
    size_t count,unresolved_ids;
    /* Found first real sequence; a found zero-action sequence is still an
     * installed player, unlike a genuinely absent list. */
    bool installed;
} MarvelSpawnInstalledProgram;

typedef enum MarvelSpawnBindStatus {
    MARVEL_SPAWN_BIND_OK,
    MARVEL_SPAWN_BIND_INVALID,
    MARVEL_SPAWN_BIND_NO_CAPACITY,
    MARVEL_SPAWN_BIND_LOOKUP_ERROR,
    MARVEL_SPAWN_BIND_UNSUPPORTED
} MarvelSpawnBindStatus;

/* Engine installs once at actual Enemy.Init and retains across pooled
 * resets. Borrowed recipes and legacy ID are only read. `ops` storage and
 * borrowed text from the verified neutral catalog must remain alive for
 * installed owner lifetime. Discard scratch contents after error. No actor
 * effects, timer, mutable cursor, FSM or stage list are owned here. */
MarvelSpawnBindStatus marvel_bind_enemy_spawn_program(MarvelSpawnRecipeLookup,void *,
    const MarvelExtId *ordered_refs,size_t ref_count,const MarvelExtId *legacy_id,
    MarvelNativeSpawnOp *ops,size_t capacity,MarvelSpawnInstalledProgram *);

typedef struct MarvelSpawnCursorObservation {
    size_t index; /* meaningful only if set; count means exhausted */
    bool set;
} MarvelSpawnCursorObservation;

const MarvelNativeSpawnOp *marvel_current_spawn_op(const MarvelSpawnInstalledProgram *,
                                                   MarvelSpawnCursorObservation);
bool marvel_spawn_player_done(const MarvelSpawnInstalledProgram *,MarvelSpawnCursorObservation,
                              bool native_current_action_done);

/* Actual main Enemy.StateSpawning completion suffix only. Query after the
 * owner has run its own action tick and verified it is at this dispatch
 * boundary. If true, call the real existing Character Idle transition. */
bool marvel_spawn_outer_requests_idle(const Enemy *,const MarvelSpawnInstalledProgram *,
    MarvelSpawnCursorObservation,bool authority,bool native_current_action_done);

#endif
