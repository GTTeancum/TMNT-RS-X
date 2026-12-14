/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Additional patch detail, separate from the stable TwgCounters ABI. */
#pragma once
#include <stdint.h>
typedef struct {
  uint64_t attempts,committed,paint_plan_ticks,copy_ticks,copy_bytes;
  uint64_t committed_pixels,committed_rects,committed_depth_quads;
} TwgPatchCounters;
void tmnxWholePatchTelemetry(TwgPatchCounters *out);
