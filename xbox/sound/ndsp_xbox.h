/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdint.h>
typedef struct {
    uint64_t frames;
    uint64_t audible_frames;
    uint64_t clipped_frames;
    uint32_t callbacks, rejected_buffers;
    uint64_t max_callback_ticks, counter_hz;
    uint32_t peak_voices, physical_opens;
    uint16_t callback_frames;
} TmnxAudioStats;
void tmnxAudioSnapshot(TmnxAudioStats *stats);

void tmnxAudioPlatformShutdown(void);
