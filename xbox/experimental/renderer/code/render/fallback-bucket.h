/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Keep the frozen TwgCounters layout; bounded fallbacks share bin seven. */
#ifndef TMNX_FALLBACK_BUCKET_H
#define TMNX_FALLBACK_BUCKET_H
#include <stddef.h>
#include <stdint.h>
enum { TMNX_OLD_REASON_CAPACITY=12,TMNX_OLD_REASON_BOUNDED=7 };
static inline void tmxRecordFallbackReason(uint32_t reason[static TMNX_OLD_REASON_CAPACITY],unsigned code){
  if(!code)return;
  const unsigned bucket=code<TMNX_OLD_REASON_CAPACITY?code:TMNX_OLD_REASON_BOUNDED;
  ++reason[bucket];
}
#endif
