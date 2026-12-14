/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <citro2d.h>
#include <stdint.h>
typedef void (*TmnxPresent)(const uint32_t *, unsigned, unsigned, unsigned, void *);
/* Top-screen RGBA8, row-major, 0xAABBGGRR on little endian. Borrowed until return. */
void tmnxRenderSetPresenter(TmnxPresent, void *);
uint8_t *tmnxRenderFramebuffer(int, int, uint16_t *, uint16_t *);
int tmnxRenderFramebufferFormat(int);
size_t tmnxRenderAllocated(void);

uint32_t tmnxTextureEpoch(void);
void tmnxTextureCacheFlush(const void *,size_t);
