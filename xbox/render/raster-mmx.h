/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stdint.h>
struct TmTd;
struct TmnxIndexBands;

/* Integer-only ABI. The caller validates extents and completes texture
 * mapping before calling. These functions are in a separate non-LTO
 * object; each restores the shared x87 register state before return. */
void tmnxMmxDepthSpan(uint32_t *z,unsigned n,uint32_t lim,uint32_t depth,bool test);
void tmnxMmxIndexed(const uint8_t *tex,const struct TmTd *dict,const uint32_t *pal,
    uint32_t *color,uint32_t *z,unsigned stride,unsigned width,unsigned height,
    const unsigned *xOff,const unsigned *rowMap,struct TmnxIndexBands *bands,
#ifdef TMNX_TILE_DEPTH
    unsigned bandX,
#endif
    uint32_t vDepth,uint32_t zMax,
    unsigned alphaReq,bool useZ,bool writeC);
#if defined(TMNX_TILE_DEPTH) && defined(TMNX_COOKED_BAND_SWEEP)
struct TmnxZIndexSweep;
void tmnxMmxIndexedBandSweep(const struct TmTd *dict,const uint32_t *pal,
    uint32_t *color,uint32_t *z,unsigned stride,const unsigned *rowMap,
    struct TmnxIndexBands *bands,const struct TmnxZIndexSweep *sweep,
    uint32_t depth,uint32_t zMax,bool cut);
#endif
#ifdef TMNX_TILE_DEPTH
/* Binary palette, depth proven to pass, and original Z store is idempotent. */
void tmnxMmxIndexedColor(const uint8_t *tex,const struct TmTd *dict,const uint32_t *pal,
    uint32_t *color,unsigned stride,unsigned width,unsigned height,
    const unsigned *xOff,const unsigned *rowMap,struct TmnxIndexBands *bands,unsigned bandX);
#endif
void tmnxMmxSolid(uint32_t *color,uint32_t *z,unsigned stride,unsigned width,
    unsigned height,uint32_t vDepth,uint32_t rgba,uint32_t zMax,bool useZ,bool writeZ);

#ifdef TMNX_FLAT_SHADOW_LANES
/* Original indexed-shader maps, exact full black tint, positive mul8 alpha;
   prechecked src/dst states. Each original pass retains its own real Z. */
void tmnxMmxFlatShadow(const uint8_t *tex,const struct TmTd *dict,const uint32_t *pal,
    uint32_t *color,uint32_t *z,unsigned stride,unsigned width,unsigned height,
    const unsigned *xOff,const unsigned *rowMap,uint32_t depth,uint32_t zMax,
    unsigned vertexAlpha,bool useZ,bool writeC);
#endif
