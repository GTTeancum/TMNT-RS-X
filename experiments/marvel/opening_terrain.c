#include "opening_terrain.h"

enum { CELL_EMPTY = 0, CELL_FLOOR = 1, CELL_WALL = 2, CELL_ROOF = 3 };
typedef struct IntRect { int l, t, r, b; } IntRect;

static unsigned le16(const uint8_t *p)
{
    return (unsigned)p[0] | (unsigned)p[1] << 8;
}

bool opening_terrain_decode(OpeningTerrain *out, const uint8_t *data, size_t size)
{
    size_t i;
    if (!out) return false;
    out->cells = NULL;
    if (!data || size != OPENING_TERRAIN_FILE_SIZE ||
        data[0] != 'M' || data[1] != 'V' || data[2] != 'Q' || data[3] != '1' ||
        le16(data + 4) != OPENING_TERRAIN_X ||
        le16(data + 6) != OPENING_TERRAIN_Y ||
        le16(data + 8) != OPENING_TERRAIN_COLS ||
        le16(data + 10) != OPENING_TERRAIN_ROWS ||
        le16(data + 12) != OPENING_TERRAIN_SCALE || le16(data + 14) != 0)
        return false;
    for (i = OPENING_TERRAIN_HEADER_SIZE; i < size; ++i)
        if (data[i] > CELL_ROOF) return false;
    out->cells = data + OPENING_TERRAIN_HEADER_SIZE;
    return true;
}

static bool coordinate(float v)
{
    /* Finite and enough margin for rect arithmetic before clipping. */
    return v >= -1000000.0f && v <= 1000000.0f;
}

static bool valid_body(OpeningBody h)
{
    return h.w > 0 && h.h > 0;
}

static IntRect hull(OpeningBody h, float x, float y)
{
    int left = (int)x + h.x, top = (int)y + h.y;
    return (IntRect){left, top, left + h.w, top + h.h};
}

static OpeningGroundResult flat_footprint(const OpeningTerrain *terrain,
                                         IntRect r)
{
    int x, y, x0, y0, x1, y1;
    bool empty = false;
    if (!terrain || !terrain->cells) return OPENING_GROUND_INVALID;
    r.l -= OPENING_TERRAIN_X;
    r.r -= OPENING_TERRAIN_X;
    r.t -= OPENING_TERRAIN_Y;
    r.b -= OPENING_TERRAIN_Y;
    if (r.l < 0 || r.t < 0 || r.r > OPENING_TERRAIN_COLS * OPENING_TERRAIN_SCALE ||
        r.b > OPENING_TERRAIN_ROWS * OPENING_TERRAIN_SCALE)
        return OPENING_GROUND_OUTSIDE;
    x0 = r.l / OPENING_TERRAIN_SCALE;
    y0 = r.t / OPENING_TERRAIN_SCALE;
    x1 = (r.r - 1) / OPENING_TERRAIN_SCALE;
    y1 = (r.b - 1) / OPENING_TERRAIN_SCALE;
    for (y = y0; y <= y1; ++y)
        for (x = x0; x <= x1; ++x) {
            uint8_t cell = terrain->cells[y * OPENING_TERRAIN_COLS + x];
            if (cell == CELL_WALL || cell == CELL_ROOF) return OPENING_GROUND_SOLID;
            if (cell == CELL_EMPTY) empty = true;
            else if (cell != CELL_FLOOR) return OPENING_GROUND_INVALID;
        }
    return empty ? OPENING_GROUND_NO_FLOOR : OPENING_GROUND_OK;
}

OpeningGroundResult opening_terrain_floor(const OpeningTerrain *terrain,
                                          OpeningBody body, float x, float y,
                                          float *floor_z)
{
    OpeningGroundResult status;
    if (!valid_body(body) || !coordinate(x) || !coordinate(y))
        return OPENING_GROUND_INVALID;
    status = flat_footprint(terrain, hull(body, x, y));
    if (status == OPENING_GROUND_OK && floor_z) *floor_z = 0.0f;
    return status;
}

static float floor_coord(float v)
{
    int q = (int)v;
    return (float)q - (v < (float)q ? 1.0f : 0.0f);
}

static bool clamp_camera(const OpeningCameraRect *c, OpeningBody body,
                         OpeningVec3 *s)
{
    IntRect r;
    if (!c || !c->active) return true;
    if (c->left < -1000000 || c->right > 1000000 ||
        c->top < -1000000 || c->bottom > 1000000 ||
        c->left >= c->right || c->top >= c->bottom ||
        c->right - c->left < body.w ||
        (c->collide_top && c->collide_bottom && c->bottom - c->top < body.h))
        return false;
    r = hull(body, s->x, s->y);
    if (r.l < c->left)
        s->x = floor_coord(s->x + (float)(c->left - r.l));
    else if (r.r > c->right)
        s->x = floor_coord(s->x + (float)(c->right - r.r));
    if (r.t < c->top && c->collide_top)
        s->y = floor_coord(s->y + (float)(c->top - r.t));
    else if (r.b > c->bottom && c->collide_bottom)
        s->y = floor_coord(s->y + (float)(c->bottom - r.b));
    return coordinate(s->x) && coordinate(s->y);
}

OpeningGroundResult opening_terrain_step(const OpeningTerrain *terrain,
                                         OpeningBody body,
                                         const OpeningCameraRect *camera,
                                         bool grounded, OpeningVec3 from,
                                         OpeningVec3 candidate, OpeningVec3 *out)
{
    IntRect a, b;
    OpeningGroundResult status;
    if (!out) return OPENING_GROUND_INVALID;
    *out = from;
    if (!valid_body(body) ||
        !coordinate(from.x) || !coordinate(from.y) || !coordinate(from.z) ||
        !coordinate(candidate.x) || !coordinate(candidate.y) || !coordinate(candidate.z))
        return OPENING_GROUND_INVALID;
    if (!grounded || from.z != 0.0f || candidate.z != 0.0f) return OPENING_GROUND_AIR;
    if (!clamp_camera(camera, body, &candidate)) return OPENING_GROUND_INVALID;
    a = hull(body, from.x, from.y);
    b = hull(body, candidate.x, candidate.y);
    if (b.l < a.l) a.l = b.l;
    if (b.t < a.t) a.t = b.t;
    if (b.r > a.r) a.r = b.r;
    if (b.b > a.b) a.b = b.b;
    status = flat_footprint(terrain, a);
    if (status == OPENING_GROUND_OK) *out = candidate;
    return status;
}
