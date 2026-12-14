/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "wire.h"
#define NVL_PATCH_ARGB 0xfdu /* internal one-pass linear texture, never emitted by a game draw */

#ifndef TMNX_NVL_VERTEX_LIMIT
#define TMNX_NVL_VERTEX_LIMIT 224
#endif
#ifndef TMNX_NVL_PALETTE_LIMIT
#define TMNX_NVL_PALETTE_LIMIT 160
#endif
enum { NVL_VERTEX_COMMANDS=TMNX_NVL_VERTEX_LIMIT, NVL_PALETTES=TMNX_NVL_PALETTE_LIMIT };
_Static_assert(NVL_PALETTES<=160,"palette DMA capacity");
_Static_assert(NVL_VERTEX_COMMANDS<=224,"224 draws + clears + scanout: less than 40 KiB contiguous packet");
typedef struct {
    Nv2Draw spec;
    uint16_t width,height;
    uint8_t format;
    const void *texels;
} NvlQueued;
/* GPU never changes HAL scanout. Reserves one low, linear color/D24 pair. */
bool nvl_drv_start(uint32_t **rawrgba,uint32_t **rawD24,unsigned *physicalBytes);
void nvl_drv_close(void);
bool nvl_drv_execute(const NvlQueued *q,unsigned n,
                     const uint32_t palette[NVL_PALETTES][256],unsigned np);
typedef struct { uint32_t rawColor,canonicalD24; } NvlSeed;
bool nvl_drv_execute_seed(const NvlQueued *q,unsigned n,
                     const uint32_t palette[NVL_PALETTES][256],unsigned np,const NvlSeed *whole);
void *nvl_drv_memory(unsigned bytes,unsigned reserve);
void nvl_drv_free(void *p);
unsigned nvl_drv_room(void);
void nvl_drv_before(void *ignore);

bool nvl_whole_run(const NvlQueued*,unsigned,const uint32_t [NVL_PALETTES][256],unsigned,const NvlSeed*,uint32_t*,uint64_t*);
bool nvl_whole_read(uint32_t*,uint32_t*);
