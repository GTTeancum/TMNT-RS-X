/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdint.h>
enum { NV2_W=400,NV2_H=240,NV2_MASK_C=1,NV2_MASK_Z=2,NV2_SWAP_UV=4,
       NV2_CMP_ALWAYS=0,NV2_CMP_GE=1,NV2_CMP_GT=2,NV2_P8=0x0b,NV2_A8=0x19 };
typedef struct {
    uint32_t tex,pal,mask,aFunc,aRef,zFunc,z24;
    float x0,y0,x1,y1,u0,v0,u1,v1;
} Nv2Draw;
_Static_assert(sizeof(Nv2Draw)==60,"GPU draw command ABI");
