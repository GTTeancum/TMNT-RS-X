/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdint.h>

static inline __attribute__((always_inline)) uint32_t blendNormal(uint32_t src,uint32_t dst){
    unsigned a=src>>24;
    if(!a)return dst;
    if(a==255)return src;
    uint32_t lo=(src&0x00ff00ffu)*a+(dst&0x00ff00ffu)*(255-a)+0x00800080u;
    uint32_t hi=((src>>8)&0x00ff00ffu)*a+((dst>>8)&0x00ff00ffu)*(255-a)+0x00800080u;
    lo+=(lo>>8)&0x00ff00ffu;
    hi+=(hi>>8)&0x00ff00ffu;
    return ((lo>>8)&0x00ff00ffu)|(hi&0xff00ff00u);
}
