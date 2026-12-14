/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Whole-frame Xbox graphics and display ownership. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {
  uint64_t frames,cached,gpu,rejected,draws,upload_bytes,prepares,uploads,submit_ticks,compose_ticks,flip_ticks,readbacks;
  uint32_t reason[12], min_phys_free, resident_high;
} TwgCounters;
void tmnxWholeTelemetry(TwgCounters *s);
void tmnxWholeBeforeTexture(const void *p);
void tmnxWholeChanged(const void *p, unsigned n);
bool tmnxWholeVideoAvailable(void);
bool tmnxWholeFlip(uint32_t physical);
bool tmnxWholeCpuScanout(void);
bool nvlOffscreenVBlank(void);
bool nvlOwnerPage(uint32_t);
