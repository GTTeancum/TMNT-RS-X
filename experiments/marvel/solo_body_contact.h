#ifndef MARVEL_SOLO_BODY_CONTACT_H
#define MARVEL_SOLO_BODY_CONTACT_H
#include "ring_flat_height.h"

enum { MARVEL_BODY_PLAYFIELD=1, MARVEL_BODY_PLAYER=2, MARVEL_BODY_BUG=4,
       MARVEL_BODY_CAMERA=1024 };

typedef struct MarvelSoloBody {
    MarvelRingPoint p,previous,intermediate,speed,max_speed;
    MarvelRingPoint camera_collision,terrain_collision;
    MarvelRingRect box;
    float floor_height,floor_ignoring_pits,time_off_ground;
    unsigned mask,type,collide_with_tiles,terrain_flags;
    int camera_offset_x,camera_offset_y;
    bool enabled,displaced_by_tick,displacement_enabled,has_scene;
    bool ignore_walls,fall_through,fell_through,wall_bound_x,wall_bound_y,camera_top,camera_bottom;
} MarvelSoloBody;

typedef struct MarvelBodyCamera {
    MarvelRingRect bounds; /* real camera collision rectangle, not ScreenZone */
    bool enabled,has_follow_position;
    float actor_z,follow_z;
} MarvelBodyCamera;

/* Position/speed are received after the source displacement tick; snapshot and
 * collider phases are separate to preserve the world scheduler's all-body order.
 * No gravity, player controls, state machine, KO, tile modifier, or actor links
 * are modeled by this bridge. Unknown profiles fail instead of inventing a wall. */
bool marvel_body_snapshot(MarvelSoloBody *);
bool marvel_body_receive_motion(MarvelSoloBody *,MarvelRingPoint p,MarvelRingPoint speed);
bool marvel_body_camera_clamp(MarvelSoloBody *,const MarvelBodyCamera *);
bool marvel_body_opening_terrain(MarvelSoloBody *,const MarvelRingFlatHeight *);
void marvel_body_finish_fallthrough(MarvelSoloBody *);
bool marvel_body_post_terrain(MarvelSoloBody *,MarvelRingReadHeight,void *,int tile_scale);
bool marvel_body_update_ground_detection(MarvelSoloBody *,float actor_dt);
bool marvel_body_going_toward_floor(const MarvelSoloBody *);
bool marvel_body_is_on_ground(const MarvelSoloBody *);
bool marvel_body_has_collided_on_z(const MarvelSoloBody *);
bool marvel_body_pair_may_collide(const MarvelSoloBody *,const MarvelSoloBody *);

#endif
