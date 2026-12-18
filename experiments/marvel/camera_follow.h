#ifndef MARVEL_CAMERA_FOLLOW_H
#define MARVEL_CAMERA_FOLLOW_H

#include "camera_handoff.h"

/* Stock Stage01 waypoint order: camera observes in the normal actor pass,
 * then the scene calls UpdatePosition after game-object PostTick/physics.
 * This is restricted to retail LineDrag, one local seat and one eligible
 * target, no network, zoom, ForceReset, custom offset, or external LockedZone.
 * Inactive list entries (e.g. the other hero during Cosmic Swap) are not counted
 * as eligible; use the actual Active/ShouldCameraTarget predicate. */
typedef struct MarvelFollowSettings {
    MarvelCameraPath path;
    float follow_accel, move_accel, min_move_speed, max_speed;
    float zoom, scene_width, scene_height, scene_offset_x, scene_offset_y;
    float collision_bottom_fraction;
} MarvelFollowSettings;

typedef struct MarvelFollowState {
    float left, top, path_ratio, drag_ratio, path_speed, move_x, move_y;
    float dest_left, dest_top, group_x, group_y;
} MarvelFollowState;

typedef struct MarvelFollowInput {
    float actor_x, actor_y, follow_x, follow_y, body_center_x, body_center_y;
    float floor_height_ignoring_pits;
    float dt, scene_speed_ratio;
    unsigned local_seats, eligible_targets, projection_mode;
    bool networked, force_reset, external_lock_zone, follow_offsets_nonzero;
    bool target_eligible, has_follow_override, body_present, scene_3d;
    bool owns_block, taken_over, follow_paused;
    MarvelCameraBlockGeometry owned_geometry;
    float zone_left, zone_top, zone_right, zone_bottom;
} MarvelFollowInput;

typedef struct MarvelFollowView {
    float center_x, center_y;
    int left, top, width, height;
    int collision_top, collision_height;
} MarvelFollowView;

bool marvel_camera_follow_step(const MarvelFollowSettings *cfg, MarvelFollowState *s,
                               MarvelFollowInput in);
bool marvel_camera_follow_view(const MarvelFollowSettings *cfg, const MarvelFollowState *s,
                               MarvelFollowView *out);

#endif
