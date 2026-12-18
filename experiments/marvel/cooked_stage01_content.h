#ifndef MARVEL_COOKED_STAGE01_CONTENT_H
#define MARVEL_COOKED_STAGE01_CONTENT_H
#include "cooked_content_source.h"
#include "cooked_height_bind.h"

typedef struct MarvelStage01NativeBuffers {
    char *path;
    size_t path_size;
    uint8_t *scene,*playfield,*staging;
    size_t scene_capacity,playfield_capacity,staging_size;
    MarvelCookedHeight *height_rows;
    size_t height_capacity;
} MarvelStage01NativeBuffers;
typedef struct MarvelStage01NativeContent {
    MarvelCookedBytes scene_bytes,playfield_bytes;
    MarvelCookedSceneData scene;
    MarvelCookedPlayfield playfield;
    MarvelCookedTileLayer collision,visible_ground;
    bool has_collision,has_ground,has_object_layer;
    size_t height_count;
    MarvelCookedHeight *height_rows;
} MarvelStage01NativeContent;

typedef enum MarvelStage01ContentStatus {
    MARVEL_NY_CONTENT_OK,MARVEL_NY_CONTENT_INPUT,MARVEL_NY_CONTENT_SCENE_STREAM,
    MARVEL_NY_CONTENT_SCENE_READER,MARVEL_NY_CONTENT_PLAYFIELD_STREAM,
    MARVEL_NY_CONTENT_PLAYFIELD_READER,MARVEL_NY_CONTENT_HEIGHT_BUDGET,MARVEL_NY_CONTENT_HEIGHT_MASK
} MarvelStage01ContentStatus;
typedef struct MarvelStage01ContentFailure {
    MarvelStage01ContentStatus stage;
    MarvelCookedContentStatus file_status;
} MarvelStage01ContentFailure;

/* Called from actual Stage.Load/Scene setter callbacks for the scoped
 * Stage01. Buf content and generated rows outlive native actor and tile
 * references. The opened Scene's own authored Playfield path chooses file.
 * Type callbacks collect actual prototypes but must not tick them or merge Art. */
MarvelStage01ContentStatus marvel_stage01_load_native_content(const MarvelCookedFileOps *,
    const MarvelCookedSceneOps *,const MarvelCookedPlayfieldOps *,const MarvelStage01NativeBuffers *,
    MarvelStage01NativeContent *,MarvelStage01ContentFailure *);
#endif
