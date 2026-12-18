#ifndef MARVEL_OPENING_TERRAIN_H
#define MARVEL_OPENING_TERRAIN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "opening_scene.h"

/* Bounded New York collision layer, not a general ParisEngine playfield. */
enum {
    OPENING_TERRAIN_X = 320,
    OPENING_TERRAIN_Y = 720,
    OPENING_TERRAIN_COLS = 61,  /* MVQ1 / legacy source crop */
    OPENING_TERRAIN_FULL_COLS = 66, /* MVQ2 / through x=848 (exclusive) */
    OPENING_TERRAIN_KO_COLS = 80, /* MVQ3 / through x=960 (exclusive) */
    OPENING_TERRAIN_ROUTE_COLS = 110, /* MVQ4 / through x=1200 (exclusive) */
    OPENING_TERRAIN_ROWS = 12,
    OPENING_TERRAIN_SCALE = 8,
    OPENING_TERRAIN_HEADER_SIZE = 16,
    OPENING_TERRAIN_FILE_SIZE = OPENING_TERRAIN_HEADER_SIZE +
                                OPENING_TERRAIN_COLS * OPENING_TERRAIN_ROWS,
    OPENING_TERRAIN_FULL_FILE_SIZE = OPENING_TERRAIN_HEADER_SIZE +
                                     OPENING_TERRAIN_FULL_COLS * OPENING_TERRAIN_ROWS,
    OPENING_TERRAIN_KO_FILE_SIZE = OPENING_TERRAIN_HEADER_SIZE +
                                   OPENING_TERRAIN_KO_COLS * OPENING_TERRAIN_ROWS,
    OPENING_TERRAIN_ROUTE_FILE_SIZE = OPENING_TERRAIN_HEADER_SIZE +
                                      OPENING_TERRAIN_ROUTE_COLS * OPENING_TERRAIN_ROWS,
    OPENING_TERRAIN_MAX_FILE_SIZE = OPENING_TERRAIN_ROUTE_FILE_SIZE
};

typedef struct OpeningTerrain {
    const uint8_t *cells;   /* Validated borrowed bytes; keep backing buffer alive. */
    uint16_t cols;           /* Validated row stride, 61/66/80/110; zero on decode failure. */
} OpeningTerrain;

typedef struct OpeningBody {
    int16_t x, y, w, h;
} OpeningBody;

typedef struct OpeningCameraRect {
    int32_t left, top, right, bottom;  /* exclusive right and bottom */
    bool active, collide_top, collide_bottom;
} OpeningCameraRect;

typedef enum OpeningGroundResult {
    OPENING_GROUND_OK = 0,
    OPENING_GROUND_SOLID,     /* wall or roof, never interpreted as flat floor */
    OPENING_GROUND_NO_FLOOR,  /* resident empty cell */
    OPENING_GROUND_OUTSIDE,   /* unknown, do not invent an edge or support */
    OPENING_GROUND_AIR,       /* grounded step not applicable */
    OPENING_GROUND_INVALID
} OpeningGroundResult;

/* Accept only the vetted local crop formats. Data must remain unmodified
 * while its decoded view is in use. Pass the actual read length, not capacity. */
bool opening_terrain_decode(OpeningTerrain *out, const uint8_t *data, size_t size);

/* Read-only XY query. Writes floor_z only on OK. Do not turn OK into an
 * unconditional land: the caller owns descending Z crossing/hit physics. */
OpeningGroundResult opening_terrain_floor(const OpeningTerrain *terrain,
                                          OpeningBody body, float x, float y,
                                          float *floor_z);

/* Camera rect must already reflect live camera zoom/navigation settings, with
 * active gated by camera collision enable and the actor's camera mask. Current
 * actors use zero camera/follow offsets on floor. NULL camera means disabled.
 * Sweep the full hull conservatively through the local ground rectangle. Reject
 * rather than simulating an unimplemented wall response. Out is from on reject. */
OpeningGroundResult opening_terrain_step(const OpeningTerrain *terrain,
                                         OpeningBody body,
                                         const OpeningCameraRect *camera,
                                         bool grounded, OpeningVec3 from,
                                         OpeningVec3 candidate, OpeningVec3 *out);

#endif
