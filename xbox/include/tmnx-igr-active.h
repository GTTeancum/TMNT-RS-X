/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_IGR_ACTIVE_H
#define TMNX_IGR_ACTIVE_H
#include <stdbool.h>
typedef enum {
    TMNX_IGR_SAVE_READY, TMNX_IGR_SAVE_PENDING, TMNX_IGR_SAVE_FAILED
} TmnxIgrSaveGate;
/* Main-thread nonblocking observation; no worker join, filesystem flush or lock. */
TmnxIgrSaveGate tmnxIgrSavePreflight(void);
void tmnxIgrAuxSaveResult(bool ok);
#endif
