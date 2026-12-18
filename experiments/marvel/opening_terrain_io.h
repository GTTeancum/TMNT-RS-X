#ifndef MARVEL_OPENING_TERRAIN_IO_H
#define MARVEL_OPENING_TERRAIN_IO_H

#include "opening_terrain.h"
#include <stdio.h>

typedef struct OpeningTerrainStorage {
    uint8_t bytes[OPENING_TERRAIN_MAX_FILE_SIZE];
} OpeningTerrainStorage;

/* The caller owns the storage as long as the runtime borrows the view.
 * Never treat filename, buffer capacity or a short fread pass as a valid
 * format. Each build chooses what exact validated width it requires. */
static bool opening_terrain_read(FILE *file, uint16_t cols,
                                 OpeningTerrainStorage *storage, OpeningTerrain *out)
{
    if(!out) return false;
    *out=(OpeningTerrain){0};
    if(!file||!storage||(cols!=OPENING_TERRAIN_COLS&&cols!=OPENING_TERRAIN_FULL_COLS&&cols!=OPENING_TERRAIN_KO_COLS))
        return false;
    const size_t n=fread(storage->bytes,1,sizeof storage->bytes,file);
    if(ferror(file)||fgetc(file)!=EOF||ferror(file))
        return false;
    OpeningTerrain parsed={0};
    if(!opening_terrain_decode(&parsed,storage->bytes,n)||parsed.cols!=cols)
        return false;
    *out=parsed;
    return true;
}

static bool opening_terrain_load(const char *path, uint16_t cols,
                                 OpeningTerrainStorage *storage, OpeningTerrain *out)
{
    FILE *f=path?fopen(path,"rb"):NULL;
    bool ok=opening_terrain_read(f,cols,storage,out);
    if(f&&fclose(f)) {
        if(out) *out=(OpeningTerrain){0};
        return false;
    }
    return ok;
}

#endif
