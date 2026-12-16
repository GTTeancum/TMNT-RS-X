/* SPDX-License-Identifier: GPL-3.0-or-later
 * Private Linux diagnostic. Never a release input backend. */
#ifndef TMH_MANUAL_H
#define TMH_MANUAL_H
#include <stdint.h>
#include <stdbool.h>
enum { TMH_MAX_POLLS=120 };
uint64_t tmhRawCounter(void); /* same monotonic clock as the native platform */
uint64_t tmhEffectiveCounter(void);
bool tmhInputBoundary(uint32_t *mask,const char *context,unsigned native_frame);
void tmhObservedPresent(void);
#endif
