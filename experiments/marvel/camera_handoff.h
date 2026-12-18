#ifndef MARVEL_CAMERA_HANDOFF_H
#define MARVEL_CAMERA_HANDOFF_H

#include <stdbool.h>
#include <stdint.h>

typedef struct MarvelCameraPath {
    float start_x, end_x, path_y; /* Recovered Level01 one-segment waypoint route. */
    int width, height;
} MarvelCameraPath;

typedef struct MarvelCameraBlockGeometry {
    float trigger_ratio, midpoint_ratio, path_min, path_max;
    int inset_left, inset_top, inset_right, inset_bottom;
    int trigger_point; /* 0 near edge / 1 center / 2 ignore the path. */
} MarvelCameraBlockGeometry;

/* Instance rectangle empty (all zero) uses the logical resolution. Only the
 * observed one-segment horizontal route and integral block geometry are supported. */
bool marvel_camera_geometry(MarvelCameraPath path, int block_x, int block_y,
                            int local_x, int local_y, int width, int height,
                            int trigger_point, MarvelCameraBlockGeometry *out);

typedef enum MarvelCameraHandoffPhase {
    MARVEL_CAMERA_WITH_PRIOR, MARVEL_CAMERA_RELEASE_PENDING, MARVEL_CAMERA_UNOWNED,
    MARVEL_CAMERA_ACQUIRE_PENDING, MARVEL_CAMERA_ACTIVATING, MARVEL_CAMERA_WAVES,
    MARVEL_CAMERA_CANDIDATE_REJECTED
} MarvelCameraHandoffPhase;

typedef struct MarvelCameraHandoff {
    MarvelCameraPath path;
    MarvelCameraBlockGeometry next;
    uint32_t camera_id, prior_id, next_id, owns;
    uint64_t last_camera_tick;
    float next_delay;
    MarvelCameraHandoffPhase phase;
    bool observed_camera_tick;
} MarvelCameraHandoff;

typedef struct MarvelCameraObservation {
    uint64_t serial; /* Increment once per actual camera tick, not per callback. */
    uint32_t active_camera, observed_owner;
    float camera_center_x, camera_center_y, live_path_ratio;
    bool authority, observed_block_fsm_done, observed_never_unlock;
    bool cutscene_takes_camera, cheat_blocks_acquisition;
} MarvelCameraObservation;

enum {
    MARVEL_CAMERA_REPROJECT_AND_UPDATE_GROUP = 1u << 0,
    MARVEL_CAMERA_RELEASED = 1u << 1,
    MARVEL_CAMERA_REQUEST_NEXT = 1u << 2,
    MARVEL_CAMERA_ACQUIRED_NEXT = 1u << 3,
    MARVEL_CAMERA_CONSUMED_REJECTED = 1u << 4,
    MARVEL_CAMERA_START_NEXT_WAVES = 1u << 5
};

typedef struct MarvelCameraEvent {
    uint32_t kind, block_id;
    float path_ratio, projected_center_x, projected_center_y;
} MarvelCameraEvent;

/* prior is already owned by this camera; no acquisition/reset is fabricated. */
bool marvel_camera_handoff_init(MarvelCameraHandoff *s, MarvelCameraPath path,
                               MarvelCameraBlockGeometry next_geometry, float next_delay,
                               uint32_t camera, uint32_t prior, uint32_t next);
MarvelCameraEvent marvel_camera_handoff_observe(MarvelCameraHandoff *s,
                                                MarvelCameraObservation o);
/* Adapter recomputes group target with prior owner still linked, then commits. */
MarvelCameraEvent marvel_camera_handoff_release(MarvelCameraHandoff *s,
                                               uint32_t camera, uint32_t still_owns,
                                               bool group_target_updated);
/* Adapter reports actual authoritative TriggerBlock result. A spent queue head
 * is not retried when the source call rejects it; camera removes it afterward. */
MarvelCameraEvent marvel_camera_handoff_acquisition(MarvelCameraHandoff *s,
                                                   uint32_t camera, uint32_t requested,
                                                   bool acquired);
/* Independent next block actor's StateActivating. Do not infer camera velocity,
 * center, or ratio from player coordinates in this scheduler. */
MarvelCameraEvent marvel_camera_handoff_block_tick(MarvelCameraHandoff *s,
                                                  uint32_t camera, uint32_t owner,
                                                  bool block_authority, float dt,
                                                  float center_x,float center_y,
                                                  float live_path_ratio);

#endif
