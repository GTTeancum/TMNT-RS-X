#ifndef MARVEL_COOKED_PLAYFIELD_READ_H
#define MARVEL_COOKED_PLAYFIELD_READ_H
#include "cooked_scene_read.h"

typedef struct MarvelCookedTileLayer {
    MarvelCookedBytes description,tileset_info,tileset_asset,priority,words;
    int16_t version,tileset_width,tile_size,tile_scale,width,height;
    float super_parallax_x,super_parallax_y;
    unsigned encoding;
    bool hidden,auto_collisions,has_parallax,has_priority;
} MarvelCookedTileLayer;
typedef struct MarvelCookedPlayfield {
    int32_t version;
    size_t declared_layers,accepted_layers;
    bool has_minimap,is_3d;
} MarvelCookedPlayfield;
typedef struct MarvelCookedPlayfieldOps {
    void *ctx;
    bool (*tile_layer)(void *,size_t source_index,const MarvelCookedTileLayer *);
    bool (*game_object_layer)(void *,size_t source_index,MarvelCookedBytes description,bool hidden);
    bool (*read_other_typed_layer)(void *,size_t source_index,MarvelCookedBytes reader,MarvelCookedReader *);
} MarvelCookedPlayfieldOps;

bool marvel_cooked_playfield_read(MarvelCookedBytes,const MarvelCookedPlayfieldOps *,MarvelCookedPlayfield *);
bool marvel_cooked_tile_word(const MarvelCookedTileLayer *,int column,int row,int32_t *index,uint8_t *effect);

typedef struct MarvelCookedTileMask { uint32_t mask,mask_with_flip; } MarvelCookedTileMask;
typedef bool (*MarvelCookedMaskOfTile)(void *,int32_t tile_index,uint8_t effect,MarvelCookedTileMask *);
/* Exact mask subset used by the entire owned Stage01 collision layer.
 * Other authored collision IDs are unsupported, not assumed empty. */
bool marvel_stage01_collision_mask(void *,int32_t tile_index,uint8_t effect,MarvelCookedTileMask *);
typedef struct MarvelCookedHeight { int16_t height,pit_detection_height,screen_space_height; uint32_t flag; } MarvelCookedHeight;

/* GenerateHeightMap path for actual resolved first Collision layer. Caller
 * provides the original Tileset/Tile mask resolver and row-major storage
 * width*height long, not normalized/cropped collision sidecars. */
bool marvel_cooked_heightmap(const MarvelCookedTileLayer *,MarvelCookedMaskOfTile,void *,
                            MarvelCookedHeight *,size_t count);
/* Distinct stock queries: clamped world HeightmapInfo with diagonal
 * slope ownership, and unprojected screen-space height (zero outside). */
bool marvel_cooked_get_height(const MarvelCookedTileLayer *,const MarvelCookedHeight *,size_t,
                              float world_x,float world_y,MarvelCookedHeight *);
bool marvel_cooked_get_screen_height(const MarvelCookedTileLayer *,const MarvelCookedHeight *,size_t,
                                     float screen_x,float screen_y,float *);
#endif
