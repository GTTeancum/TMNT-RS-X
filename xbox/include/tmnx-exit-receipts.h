/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_EXIT_RECEIPTS_H
#define TMNX_EXIT_RECEIPTS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    TMNX_AC97_NO_PORT_OPEN,
    TMNX_AC97_OPEN_NO_RELEASE_RESULT,
    TMNX_AC97_RELEASE_SAW_BOTH_DCH,
    TMNX_AC97_RELEASE_NO_DCH_PROOF
} TmnxAc97ReleaseEvidence;

typedef struct {
    TmnxAc97ReleaseEvidence last;
    bool incompleteReleaseObserved;  /* Sticky even after a subsequent open. */
} TmnxAc97ExitReceipt;

typedef enum {
    TMNX_SAVE_NO_REQUEST,
    TMNX_SAVE_RESULT_UNCONFIRMED,
    TMNX_SAVE_WRITE_REPORTED_OK,
    TMNX_SAVE_WRITE_REPORTED_FAILURE,
    TMNX_SAVE_QUEUE_SUPERSEDED
} TmnxSaveWriteEvidence;

typedef enum {
    TMNX_SAVE_DURABILITY_UNATTESTED  /* No filesystem durability receipt yet. */
} TmnxSaveDurabilityEvidence;

typedef struct {
    uint32_t latestRequest;     /* Actual writeSave request, sync or queued. */
    uint32_t lastCompleted;     /* Last tracked writeSave to return. */
    uint32_t latestQueued;      /* Most recent background admission, or zero. */
    TmnxSaveWriteEvidence latestResult;
    TmnxSaveWriteEvidence queuedResult;
    TmnxSaveDurabilityEvidence durability;
} TmnxSaveExitReceipt;

typedef struct {
    TmnxAc97ExitReceipt ac97;
    TmnxSaveExitReceipt save;
} TmnxExitReceipts;

/* Runtime owner only. False before the normal gfxExit snapshot; does not
 * block, touch hardware/storage, or grant permission to reboot. */
bool tmnxReadExitReceipts(TmnxExitReceipts *out);

/* Private producer hooks; only legal for the final runtime owner AFTER the
 * existing worker joins and endpoint closes, respectively. These read
 * title-owned memory only, never a destroyed mutex, file or MMIO register. */
TmnxSaveExitReceipt tmnxSaveReceiptAfterWorkersStopped(void);
TmnxAc97ExitReceipt tmnxAc97ReceiptAfterAudioClosed(void);

#endif
