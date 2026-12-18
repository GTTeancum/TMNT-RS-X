#ifndef MARVEL_STOCK_SCENE_CAMERA_COLLISION_H
#define MARVEL_STOCK_SCENE_CAMERA_COLLISION_H
#include "solo_body_contact.h"

typedef struct MarvelStockPhysicalCamera {
    float x,y,size_x,size_y,zoom,navigable_from_bottom;
    bool present,base_collisions_enabled,is_beat_em_up,taken_over,permit_bounds;
} MarvelStockPhysicalCamera;
typedef struct MarvelStockBodyFollow {
    float actor_z,follow_z;
    bool has_follow_z;
} MarvelStockBodyFollow;

bool marvel_stock_camera_physical_bounds(MarvelStockPhysicalCamera,MarvelRingRect *,bool *active);
bool marvel_stock_camera_clamp_one(MarvelSoloBody *,MarvelRingRect,MarvelStockBodyFollow);
#endif
