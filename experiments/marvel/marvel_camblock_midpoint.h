#ifndef MARVEL_CAMBLOCK_MIDPOINT_H
#define MARVEL_CAMBLOCK_MIDPOINT_H

#include "camera.h"
#include "gametypes.h"

typedef enum MarvelCamblockMidpointStatus {
    MARVEL_CAMBLOCK_MIDPOINT_INVALID,
    MARVEL_CAMBLOCK_MIDPOINT_NO_PROJECTION,
    MARVEL_CAMBLOCK_MIDPOINT_FOUND
} MarvelCamblockMidpointStatus;

/* WaypointContainer.GetClosestPos(world integer zone center, false).
 * Uses the existing StageCamera's authored waypoints and segment lengths;
 * does not change camera position, drag state, path progress or trigger
 * ratio. Call only with the actual resolved world rectangle and untruncated
 * path after cameraInit. Invalid leaves *ratio unchanged. A valid path
 * with no source-compatible projection returns NO_PROJECTION and -FLT_MAX. */
MarvelCamblockMidpointStatus marvel_camblock_midpoint(const StageCamera *,Rect world_zone,
                                                      float *ratio);
#endif
