/* SPDX-License-Identifier: GPL-3.0-or-later */
/* cc -std=c11 -O2 -Wall -Wextra -Werror xbox/render/presenter-test.c -o presenter-test */
#include "presenter.h"
#include <assert.h>
#include <stdio.h>

enum { SRC_PITCH = 413, DST_PITCH = 656, ROWS = 241 };
static uint32_t in[ROWS*SRC_PITCH], out[(TMNX_OUT_H + 1)*DST_PITCH];
static const uint32_t src_fence = 0x1e91317au, dst_fence = 0xffffff23u;
static TmnxScanout s;

static uint32_t authored(unsigned x,unsigned y,unsigned seed){
    /* Distinct edge color, diagonal and alpha: conversion must keep all RGB,
       including pixels whose source alpha is zero. */
    return ((x*23+y*7+seed)&255) | (((x+y*29+seed)&255)<<8) |
           (((x*11+y*43+seed)&255)<<16) | ((((x^y)+seed)&255)<<24);
}
static void fixture(unsigned w,unsigned h,unsigned x0,unsigned y0,unsigned cw,unsigned ch,unsigned seed) {
    for (size_t i = 0; i < sizeof(in)/sizeof(*in); ++i) in[i] = src_fence;
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) in[y*SRC_PITCH+x] = authored(x,y,seed);
    assert(tmnxScanoutBlit(&s,out,DST_PITCH,in,SRC_PITCH,w,h,false));
    assert(s.x==x0 && s.y==y0 && s.w==cw && s.h==ch);
    for (unsigned y = 0; y <= TMNX_OUT_H; ++y) {
        for (unsigned x = 0; x < DST_PITCH; ++x) {
            uint32_t expected = dst_fence;
            if (y < TMNX_OUT_H && x < TMNX_OUT_W) {
                expected = 0xff000000u;
                if (x >= x0 && x < x0+cw && y >= y0 && y < y0+ch) {
                    unsigned ix = (unsigned)((x-x0+0.5)*(double)w/cw);
                    unsigned iy = (unsigned)((y-y0+0.5)*(double)h/ch);
                    uint32_t input = authored(ix,iy,seed);
                    const uint8_t *rgba_bytes=(const uint8_t *)&input;
                    const uint8_t bytes[]={rgba_bytes[2],rgba_bytes[1],rgba_bytes[0],255};
                    memcpy(&expected,bytes,sizeof bytes);
                }
            }
            assert(out[y*DST_PITCH+x] == expected);
        }
    }
    for (unsigned y = 0; y < ROWS; ++y)
        for (unsigned x = 0; x < SRC_PITCH; ++x)
            assert(in[y*SRC_PITCH+x] == (y < h && x < w ? authored(x,y,seed) : src_fence));
}

int main(void){
    for (size_t i=0; i<sizeof(out)/sizeof(*out); ++i) out[i]=dst_fence;
    assert(tmnxScanoutXrgb(0x020000ffu) == 0xffff0000u);
    assert(tmnxScanoutXrgb(0x3800ff00u) == 0xff00ff00u);
    assert(tmnxScanoutXrgb(0xffff0000u) == 0xff0000ffu);
    fixture(400,240,0,48,640,384,0);
    fixture(400,240,0,48,640,384,17); /* same geometry: no stale bars */
    fixture(320,240,0,0,640,480,53);
    fixture(80,240,240,0,160,480,99); /* portrait: new side bars */
    fixture(400,240,0,48,640,384,101); /* no old sidebar from previous fit */
    s.wide=true;
    fixture(400,240,20,0,600,480,101); /* same source/size, different aspect */
    fixture(400,240,20,0,600,480,17);
    fixture(320,240,80,0,480,480,53);
    fixture(80,240,260,0,120,480,99);
    fixture(400,240,20,0,600,480,101);
    s.wide=false;
    fixture(400,240,0,48,640,384,101);
    assert(!tmnxScanoutBlit(&s,out,DST_PITCH,in,399,400,240,false));
    assert(!tmnxScanoutBlit(&s,out,639,in,SRC_PITCH,400,240,false));
    assert(!tmnxScanoutBlit(&s,out,DST_PITCH,in,SRC_PITCH,0,240,false));
    assert(!tmnxScanoutBlit(&s,out,DST_PITCH,in,SRC_PITCH,400,2049,false));
    assert(!tmnxScanoutBlit(&s,out,DST_PITCH,in,UINT32_MAX,400,240,false));
    puts("PASS 11 aspect/geometry frames (3379200 pixels), pitch/fences and RGB equivalence");
    return 0;
}
