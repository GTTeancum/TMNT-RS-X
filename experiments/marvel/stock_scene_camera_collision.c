#include "stock_scene_camera_collision.h"
#include <math.h>
#include <limits.h>

static bool in_i4(float at)
{
    return isfinite(at)&&(double)at>=INT32_MIN&&(double)at<=INT32_MAX;
}
bool marvel_stock_camera_physical_bounds(MarvelStockPhysicalCamera c,MarvelRingRect *out,bool *active)
{
    if (!out||!active) return false;
    *active=false;
    *out=(MarvelRingRect){0};
    if (!c.present||!c.base_collisions_enabled||(c.is_beat_em_up&&(c.taken_over||!c.permit_bounds)))
        return true;
    if (!(c.zoom>0.0f)||!isfinite(c.zoom)||!in_i4(c.x)||!in_i4(c.y)) return false;
    const float w=c.size_x/c.zoom,h=c.size_y/c.zoom;
    if (!in_i4(w)||!in_i4(h)||w<1.0f||h<1.0f) return false;
    MarvelRingRect a={(int)c.x,(int)c.y,(int)w,(int)h};
    if (c.is_beat_em_up) {
        const float estate=(float)a.h*c.navigable_from_bottom;
        if (!in_i4(estate)) return false;
        const int live_h=(int)estate;
        const int64_t y=(int64_t)a.y+a.h-live_h;
        if (y<INT32_MIN||y>INT32_MAX||live_h<1) return false;
        a.y=(int)y;a.h=live_h;
    }
    *out=a;
    *active=true;
    return true;
}
bool marvel_stock_camera_clamp_one(MarvelSoloBody *b,MarvelRingRect bounds,MarvelStockBodyFollow o)
{
    if (!b) return false;
    b->camera_collision=(MarvelRingPoint){0};
    if (!(b->mask&MARVEL_BODY_CAMERA)) return true;
    const MarvelBodyCamera c={.bounds=bounds,.enabled=true,.has_follow_position=o.has_follow_z,
                               .actor_z=o.actor_z,.follow_z=o.follow_z};
    return marvel_body_camera_clamp(b,&c);
}
