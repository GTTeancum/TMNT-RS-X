#ifndef MARVEL_VAULT_MENU_LAYOUT_H
#define MARVEL_VAULT_MENU_LAYOUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    float x, y;
} MarvelVaultMenuPoint;

typedef struct {
    size_t item_index;     /* The native selection/item index, center = 0. */
    size_t catalog_index;  /* Only available when center is false. */
    uint64_t authored_item; /* Actual typed row handle, zero only for center. */
    bool center;
    MarvelVaultMenuPoint point;
} MarvelVaultMenuCell;

/* Requires actual CubeSelectionMenu.Position2D and ordered live
 * GameSettings.CosmicVaultItems. Stable row handles are for materializing
 * the shared menu-owned icon/list pair, not reconstructing content. Emits
 * center first, then each catalog row once in stock order without drawing,
 * mutating save state, enabling input or synthesizing disabled content.
 * A false return after staging must not restart blindly or publish a
 * partial list. Each callback is synchronous. */
bool marvel_vault_visit_layout(
    MarvelVaultMenuPoint origin, size_t authored_count, void *context,
    bool (*typed_item_at)(void *, size_t, uint64_t *actual_item),
    bool (*stage_cell)(void *, const MarvelVaultMenuCell *));

#endif
