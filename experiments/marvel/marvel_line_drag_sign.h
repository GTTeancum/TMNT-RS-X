#ifndef MARVEL_LINE_DRAG_SIGN_H
#define MARVEL_LINE_DRAG_SIGN_H
#include <math.h>
typedef enum {
    MARVEL_LINE_DRAG_SIGN_SKIP, MARVEL_LINE_DRAG_SIGN_APPLY, MARVEL_LINE_DRAG_SIGN_UNSUPPORTED
} MarvelLineDragSignStatus;
static inline MarvelLineDragSignStatus marvel_line_drag_signed_distance(
    float distance, float offset_x, float direction_x, float *out)
{
    /* Exactly the IL's ordered >0 fall-through, before Math.Sign. */
    if (!(distance > 0.0f)) return MARVEL_LINE_DRAG_SIGN_SKIP;
    if (!out || isnan(offset_x) || isnan(direction_x))
        return MARVEL_LINE_DRAG_SIGN_UNSUPPORTED;
    const int a = (offset_x > 0.0f) - (offset_x < 0.0f);
    const int b = (direction_x > 0.0f) - (direction_x < 0.0f);
    const float d = distance - 0.0f;
    *out = a == b ? d : -d;
    return MARVEL_LINE_DRAG_SIGN_APPLY;
}
#endif
