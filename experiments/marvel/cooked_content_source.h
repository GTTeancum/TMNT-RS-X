#ifndef MARVEL_COOKED_CONTENT_SOURCE_H
#define MARVEL_COOKED_CONTENT_SOURCE_H
#include "cooked_deflate.h"

typedef struct MarvelCookedFileOps {
    void *ctx;
    bool (*open_relative)(void *,const char *terminated_path,void **handle);
    bool (*pull)(void *,void *handle,void *out,size_t capacity,size_t *count);
    void (*close)(void *,void *handle);
} MarvelCookedFileOps;

typedef enum MarvelCookedContentStatus {
    MARVEL_COOKED_CONTENT_OK,MARVEL_COOKED_CONTENT_BAD_PATH,
    MARVEL_COOKED_CONTENT_MISSING,MARVEL_COOKED_CONTENT_STREAM,
    MARVEL_COOKED_CONTENT_CORRUPT,MARVEL_COOKED_CONTENT_LIMIT,MARVEL_COOKED_CONTENT_BACKEND
} MarvelCookedContentStatus;

/* Extensionless owned logical typed asset opens loose .zpbn from the
 * injected retail content root. Caller owns buffer lifetimes and is not
 * required to publish game files or use a host-specific file layout. */
MarvelCookedContentStatus marvel_cooked_open_typed(MarvelCookedBytes logical_path,
                                                   const MarvelCookedFileOps *,
                                                   char *path_buf,size_t path_room,
                                                   uint8_t *bytes,size_t max_decoded,
                                                   uint8_t *staging,size_t staging_size,
                                                   MarvelCookedBytes *decoded);
#endif
