/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stdint.h>
/* Stock pinned PBKit allocates additional guard space, which we do not use.
 * Reserve one full dword inside the main ring for PBKit's wrap jump. */
enum { NvfBytes=128u*1024u, NvfWords=NvfBytes/4u, NvfGuard=1u,
       NvfFixed=192u, NvfPerQuad=38u, NvfMax=224u };
static inline unsigned nvfBound(unsigned n) {
    return n<=NvfMax ? NvfFixed+NvfPerQuad*n : 0;
}
static inline bool nvfWrap(unsigned used,unsigned need) {
    return used>NvfWords-NvfGuard || !need || need>NvfWords-NvfGuard-used;
}
