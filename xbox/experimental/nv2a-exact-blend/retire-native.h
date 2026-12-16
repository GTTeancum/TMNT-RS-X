/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_RETIRE_NATIVE_H
#define TMNX_RETIRE_NATIVE_H
#include "driver.h"
enum TmnNativePoll { TMN_NATIVE_FAULT, TMN_NATIVE_BUSY, TMN_NATIVE_READY };
/* Must be called by the sole platform render producer while CPU front is
   confirmed. While a ticket is pending, use only CPU-local work; no PBKit
   methods, DMA-buffer allocations/mutations or source/cache lease release.
   Caller must quarantine on fault, not flip stale pixels or free storage. */
bool nvlAsyncBegin(uint32_t cpu);
uint64_t nvlAsyncSubmit(const NvlQueued*,unsigned,const uint32_t [NVL_PALETTES][256],unsigned,const NvlSeed *,uint64_t*);
enum TmnNativePoll nvlAsyncPoll(uint64_t ticket);
bool nvlAsyncFlip(uint64_t ticket);
bool nvlAsyncDrop(uint64_t ticket);
bool nvlAsyncMutationAllowed(void);
bool nvlAsyncObserveCpu(uint32_t prior);
#endif
