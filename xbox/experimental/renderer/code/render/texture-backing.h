/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A native texture owns its addressable pixels, or an interpreter descriptor
   plus a separate immutable backing. Texel address space need not correspond
   to a single host/Xbox address range. Do not extend an opaque descriptor by
   the decoded dimensions of a virtual image. */
typedef struct {uintptr_t at; size_t n;} TmxTexSpan;
typedef struct {TmxTexSpan a,b;} TmxTexBacking;

static inline TmxTexSpan tmxTexSpan(const void *p,size_t n){
  return (TmxTexSpan){(uintptr_t)p,n};
}
static inline TmxTexBacking tmxTexDense(const void *data,size_t n){
  return (TmxTexBacking){tmxTexSpan(data,n),{0,0}};
}
static inline TmxTexBacking tmxTexPacked(const void *handle,size_t handleBytes,
                                         const void *encoded,size_t encodedBytes){
  return (TmxTexBacking){tmxTexSpan(handle,handleBytes),tmxTexSpan(encoded,encodedBytes)};
}
static inline bool tmxTexOverlaps(TmxTexSpan a,TmxTexSpan b){
  if(!a.at||!a.n||!b.at||!b.n)return false;
  return a.at<=b.at ? b.at-a.at<a.n : a.at-b.at<b.n;
}
static inline bool tmxTexTouches(TmxTexBacking texture,TmxTexBacking change){
  return tmxTexOverlaps(texture.a,change.a)||tmxTexOverlaps(texture.b,change.a)||
    tmxTexOverlaps(texture.a,change.b)||tmxTexOverlaps(texture.b,change.b);
}
