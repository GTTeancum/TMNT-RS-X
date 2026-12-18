#ifndef MARVEL_COOKED_DEFLATE_H
#define MARVEL_COOKED_DEFLATE_H
#include "cooked_scene_read.h"

typedef enum MarvelCookedInflateStatus {
    MARVEL_COOKED_INFLATE_OK,MARVEL_COOKED_INFLATE_INPUT,
    MARVEL_COOKED_INFLATE_LIMIT,MARVEL_COOKED_INFLATE_INVALID,
    MARVEL_COOKED_INFLATE_BACKEND
} MarvelCookedInflateStatus;
typedef bool (*MarvelCookedPull)(void *,void *into,size_t capacity,size_t *count);
/* Reader returns zero only on EOF. Callers give the owned decompressed-byte
 * storage and explicit budget; no temp directory or copied media required.
 * Uses standard raw DEFLATE, not a key, wrapper bypass or asset conversion. */
MarvelCookedInflateStatus marvel_cooked_inflate(MarvelCookedPull,void *,
                                                uint8_t *out,size_t capacity,
                                                uint8_t *staging,size_t staging_bytes,
                                                MarvelCookedBytes *decoded);
#endif
