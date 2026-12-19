/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include "depth-ranges.h"

enum { TMNX_SWEEP_BANDS=TMNX_ZMAX_H/TMNX_ZTH, TMNX_SWEEP_RUNS=TMNX_ZTILES };
typedef struct {
    uint16_t end;       /* Exclusive X, relative to the original clipped quad. */
    uint8_t flags;      /* Same conservative pre-draw TMNX_Z* classification. */
    uint8_t reserved;
} TmnxZSweepRun;

typedef struct {
    uint16_t first,count;
    uint16_t end;       /* Exclusive Y, relative to the original clipped quad. */
} TmnxZSweepBand;

typedef struct TmnxZIndexSweep {
    uint16_t count;
    TmnxZSweepBand band[TMNX_SWEEP_BANDS];
    TmnxZSweepRun run[TMNX_SWEEP_RUNS];
} TmnxZIndexSweep;

_Static_assert(sizeof(TmnxZIndexSweep)<=3328, "bounded Xbox draw scratch");
