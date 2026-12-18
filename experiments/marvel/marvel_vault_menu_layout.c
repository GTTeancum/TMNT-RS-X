#include "marvel_vault_menu_layout.h"

#include <limits.h>

bool marvel_vault_visit_layout(
    MarvelVaultMenuPoint origin, size_t authored_count, void *context,
    bool (*typed_item_at)(void *, size_t, uint64_t *),
    bool (*stage_cell)(void *, const MarvelVaultMenuCell *))
{
    if (!stage_cell || (authored_count && !typed_item_at) ||
        authored_count >= INT32_MAX)
        return false;

    const MarvelVaultMenuCell center = {
        .item_index = 0, .catalog_index = 0, .authored_item = 0,
        .center = true, .point = origin
    };
    if (!stage_cell(context, &center))
        return false;

    static const MarvelVaultMenuPoint step[6] = {
        { 16.0f, -8.0f }, { 16.0f, 8.0f }, { 0.0f, 16.0f },
        { -16.0f, 8.0f }, { -16.0f, -8.0f }, { 0.0f, -16.0f }
    };
    size_t row = 0;
    for (int32_t ring = 1; row < authored_count; ++ring) {
        const int32_t edge = -16 * ring;
        MarvelVaultMenuPoint point = {(float)edge, (float)edge * 0.5f};
        for (size_t side = 0; side < sizeof(step) / sizeof(step[0]) &&
             row < authored_count; ++side) {
            for (int32_t j = 0; j < ring && row < authored_count; ++j, ++row) {
                point.x += step[side].x;
                point.y += step[side].y;
                MarvelVaultMenuCell cell = {
                    .item_index = row + 1,
                    .catalog_index = row,
                    .center = false,
                    .point = {origin.x + point.x, origin.y + point.y}
                };
                if (!typed_item_at(context, row, &cell.authored_item) ||
                    !cell.authored_item || !stage_cell(context, &cell))
                    return false;
            }
        }
    }
    return true;
}
