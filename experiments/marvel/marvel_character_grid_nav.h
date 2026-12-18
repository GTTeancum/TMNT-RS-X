#ifndef MARVEL_CHARACTER_GRID_NAV_H
#define MARVEL_CHARACTER_GRID_NAV_H

#include <stdbool.h>
#include <stddef.h>

/* Snapshot of the real mode-0 SelectionItem fields, in control Items order.
 * Lock/claim/update decisions remain with the panel that owns these items. */
typedef struct {
    float x, y;
    bool disabled, hidden;
} MarvelCharacterGridItem;

typedef enum {
    MARVEL_GRID_INVALID = -1,
    MARVEL_GRID_UNCHANGED = 0,
    MARVEL_GRID_MOVED = 1
} MarvelCharacterGridResult;

/* Separate pre-input validity repair, not a directional fallback. */
MarvelCharacterGridResult marvel_character_grid_validate(
    const MarvelCharacterGridItem *items, size_t count, size_t current,
    size_t *next);

/* Takes the actual menu action's direction (X first, positive Y is Up).
 * Caller remains responsible for exact input timing, cursor, selection update
 * and confirmation; never call this for carousel, palettes, or TMNT default. */
MarvelCharacterGridResult marvel_character_grid_move(
    const MarvelCharacterGridItem *items, size_t count, size_t current,
    float control_x, float control_y, float max_move_distance,
    float dot_restriction, size_t *next);

#endif
