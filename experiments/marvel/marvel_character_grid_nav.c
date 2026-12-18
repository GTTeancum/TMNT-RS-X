#include "marvel_character_grid_nav.h"

#include <math.h>

static bool chooseable(const MarvelCharacterGridItem *item)
{
    return !item->disabled && !item->hidden;
}

/* FNA Vector2 evaluates squared terms, a sum, then Math.Sqrt in double
 * and casts the root back to float. Preserve separate rounded operations. */
static float squared(float x, float y)
{
    volatile float xx = x * x, yy = y * y;
    return xx + yy;
}

MarvelCharacterGridResult marvel_character_grid_validate(
    const MarvelCharacterGridItem *items, size_t count, size_t current,
    size_t *next)
{
    if (!items || !next || current >= count)
        return MARVEL_GRID_INVALID;
    *next = current;
    if (chooseable(&items[current]))
        return MARVEL_GRID_UNCHANGED;
    size_t i = current;
    for (size_t remaining = count; remaining; --remaining) {
        if (++i == count)
            i = 0;
        if (chooseable(&items[i])) {
            *next = i;
            return MARVEL_GRID_MOVED;
        }
    }
    return MARVEL_GRID_UNCHANGED;
}

MarvelCharacterGridResult marvel_character_grid_move(
    const MarvelCharacterGridItem *items, size_t count, size_t current,
    float control_x, float control_y, float max_move_distance,
    float dot_restriction, size_t *next)
{
    if (!items || !next || current >= count)
        return MARVEL_GRID_INVALID;
    *next = current;

    float direction_x = 0.f, direction_y = 0.f;
    if (control_x > 0.f) direction_x = 1.f;
    else if (control_x < 0.f) direction_x = -1.f;
    else if (control_y > 0.f) direction_y = -1.f;
    else if (control_y < 0.f) direction_y = 1.f;
    else return MARVEL_GRID_UNCHANGED;

    size_t forward = count, reverse = count;
    float forward_dot = .5f, reverse_dot = -.5f;
    float forward_d2 = 0.f, reverse_d2 = 0.f;
    for (size_t i = 0; i < count; ++i) {
        if (i == current || !chooseable(&items[i]))
            continue;
        float x = items[i].x - items[current].x;
        float y = items[i].y - items[current].y;
        float d2 = squared(x, y);
        float length = (float)sqrt((double)d2);
        if (length > max_move_distance)
            continue;
        if (x != 0.f || y != 0.f) {
            float inverse = 1.f / length;
            x *= inverse;
            y *= inverse;
        }
        volatile float dx = x * direction_x, dy = y * direction_y;
        float dot = dx + dy;
        if ((dot > forward_dot && dot > dot_restriction) ||
            (dot == forward_dot && d2 < forward_d2)) {
            forward = i;
            forward_dot = dot;
            forward_d2 = d2;
        }
        if ((dot < reverse_dot && dot < -dot_restriction) ||
            (dot == reverse_dot && d2 > reverse_d2)) {
            reverse = i;
            reverse_dot = dot;
            reverse_d2 = d2;
        }
    }
    if (forward != count)
        *next = forward;
    else if (reverse != count)
        *next = reverse;
    return *next == current ? MARVEL_GRID_UNCHANGED : MARVEL_GRID_MOVED;
}
