/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_GPU_REPLAY_WIRE_H
#define TMNX_GPU_REPLAY_WIRE_H
#include <stdint.h>
enum { PR_MAGIC=0x31475250u,PR_LOCAL_VERSION=1,PR_VERSION=2,PR_FRAMES=4,PR_TEX=128,PR_DRAWS=224,PR_PAL=160,PR_PIXELS=400*240,
       PR_CAP=6u<<20,PR_FREE=8u<<20,PR_TEXTURE_MAX=1u<<20 };
/* Little-endian private proof, not an asset format. Fixed no-packing ABI. */
typedef struct {uint32_t magic,version,frames,role;} PrHeader;
typedef struct {uint8_t tag[16];} PrPair;
typedef struct {uint32_t frame,draws,palettes,textures,argb,d24,expected_crc,expected_depth_crc;} PrFrame;
typedef struct {uint32_t id,w,h,fmt,bytes,crc;} PrTexture;
_Static_assert(sizeof(PrHeader)==16&&sizeof(PrPair)==16&&sizeof(PrFrame)==32&&sizeof(PrTexture)==24,"proof wire");
#endif
