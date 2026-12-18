/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_VIDEO_MODE_H
#define TMNX_VIDEO_MODE_H
#include <stdbool.h>
#include <hal/video.h>

/* The exact mode word the staged, pinned HAL passed to AvSetDisplayMode;
   zero when the last mode selection found no compatible output. */
DWORD tmnxVideoActiveModeWord(void);

/* Scan type stays with the HAL. Only an unambiguous dashboard widescreen
   preference on a TV encoder path changes the display pixel aspect. */
static inline bool tmnxVideoWidescreen(DWORD settings, DWORD mode_word)
{
    if (!mode_word || (settings & (VIDEO_WIDESCREEN | VIDEO_LETTERBOX)) != VIDEO_WIDESCREEN)
        return false;
    switch (settings & VIDEO_ADAPTER_MASK) {
    case AV_PACK_STANDARD:
    case AV_PACK_RFU:
    case AV_PACK_SCART:
    case AV_PACK_HDTV:
    case AV_PACK_SVIDEO:
        return true;
    default: /* No/unknown AV pack, or square-pixel VGA. */
        return false;
    }
}
#endif
