#ifndef MARVEL_WEB_PULL_EXT_RECORDS_H
#define MARVEL_WEB_PULL_EXT_RECORDS_H
#include "marvel_extension_records.h"

enum {
    MARVEL_EXT_WEB_USING_PLAYER = 1,
    MARVEL_EXT_WEB_COSMIC_GHOST_RIDER = 2
};

typedef struct {
    MarvelExtId authored_object_id;
    MarvelExtText source_container;
    uint32_t source_row, owner_kind;
    uint32_t can_activate; /* canonical bool, independently decoded by typed owner */
    MarvelExtText rope_set_key, anchor_name, tip_idle_id, tip_grazed_id;
    uint32_t clip_binding_verified, verified_clip_count;
    MarvelExtText authored_set_identity, packed_source_set_identity;
    int32_t resolved_idle_clip, resolved_grazed_clip; /* -1 is explicitly empty or no verified binding */
} MarvelExtWebPullOwner;

typedef struct {
    MarvelExtText source_set_key, authored_asset_identity, shader_palette_file;
    int32_t base_texture_count; /* exact source scalar, not one if missing/invalid */
    MarvelExtRows texture_names, palette_names; /* ordered authored strings, separate domains */
    MarvelExtRows clips;
} MarvelExtWebPullSet;

typedef struct {
    MarvelExtText name;
    MarvelExtRows frames;
} MarvelExtWebPullClip;

typedef struct {
    int32_t source_x, source_y, source_w, source_h;
    float authored_x, authored_y; /* original Frame.Pos, not rotated/flipped runtime origin */
    uint8_t texture_id;
} MarvelExtWebPullFrame;
#endif
