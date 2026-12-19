/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Direct dashboard return after the ordinary global controller update.
 * No title worker/renderer teardown, no implicit CRT reboot route. */
#include "tmnx-igr-active.h"

enum { TMNX_IGR_NPAD = 4, TMNX_IGR_LEVEL = 7680, TMNX_IGR_PAGE = 0x1000 };
_Static_assert(sizeof(LAUNCH_DATA_PAGE) == TMNX_IGR_PAGE, "nxdk launch page layout");

extern int tmnxSdlIgrTryFreeze(void);
extern int tmnxAc97IgrPreflight(void);
extern int tmnxAc97IgrStop(void);

typedef struct {
    SDL_JoystickID instance;
    bool attached, primed, priorFull;
} TmnxIgrActivePad;
static TmnxIgrActivePad tmnxIgrPads[TMNX_IGR_NPAD];
static unsigned tmnxIgrPendingSeat;
static SDL_JoystickID tmnxIgrPendingInstance;
static Uint32 tmnxIgrPendingSince;

static bool tmnxIgrAuxSaveFailed;

void tmnxIgrAuxSaveResult(bool ok)
{
    if (!ok) tmnxIgrAuxSaveFailed = true; /* Existing aux producers are main-thread only. */
}

static void tmnxIgrForgetPad(unsigned seat)
{
    if (seat < TMNX_IGR_NPAD) tmnxIgrPads[seat] = (TmnxIgrActivePad){0};
}

static unsigned tmnxIgrReadChord(SDL_GameController *const *owners, unsigned count,
                                 unsigned *held)
{
    unsigned request = 0;
    *held = 0;
    SDL_LockJoysticks();
    for (unsigned i = 0; i < count && i < TMNX_IGR_NPAD; ++i) {
        TmnxIgrActivePad *slot = tmnxIgrPads + i;
        SDL_GameController *owner = owners[i];
        SDL_Joystick *joy = owner && SDL_GameControllerGetAttached(owner) ?
                           SDL_GameControllerGetJoystick(owner) : NULL;
        if (!joy || SDL_JoystickNumAxes(joy) != 6 || SDL_JoystickNumButtons(joy) != 10) {
            *slot = (TmnxIgrActivePad){0};
            continue;
        }
        SDL_JoystickID id = SDL_JoystickInstanceID(joy);
        if (id < 0) {
            *slot = (TmnxIgrActivePad){0};
            continue;
        }
        if (!slot->attached || slot->instance != id)
            *slot = (TmnxIgrActivePad){.instance=id,.attached=true};
        /* Exact Perfect-Dark-X LT/RT + Back/Black, not mapped game keys. */
        bool lt = SDL_JoystickGetAxis(joy, 2) > TMNX_IGR_LEVEL;
        bool rt = SDL_JoystickGetAxis(joy, 5) > TMNX_IGR_LEVEL;
        bool back = SDL_JoystickGetButton(joy, 6) != 0;
        bool black = SDL_JoystickGetButton(joy, 5) != 0;
        bool full = lt && rt && back && black;
        if (full) *held |= 1u << i;
        if (full && !slot->priorFull && slot->primed && !request)
            request = i + 1;
        /* No initial zero/neutral SDL buffer can prime this path. A first
         * held-full report is ignored until an incomplete report follows it. */
        if (!slot->primed && !full &&
            (lt || rt || back || black || slot->priorFull ||
             SDL_JoystickGetButton(joy, 0) || SDL_JoystickGetButton(joy, 7)))
            slot->primed = true;
        slot->priorFull = full;
    }
    SDL_UnlockJoysticks();
    return request;
}

static _Noreturn void tmnxIgrLaunch(PLAUNCH_DATA_PAGE page, DWORD title)
{
    /* Exact PDX/nxdk Dashboard intent and cache publication, no disk path
     * and no fallback system reboot when a preflight cannot be satisfied. */
    LaunchDataPage = page;
    MmPersistContiguousMemory(page, TMNX_IGR_PAGE, TRUE);
    memset(page, 0, TMNX_IGR_PAGE);
    page->Header.dwLaunchDataType = LDT_LAUNCH_DASHBOARD;
    page->Header.dwTitleId = title;
    page->Header.dwFlags = 0;
    __asm__ __volatile__("sfence\n\twbinvd" ::: "memory");
    HalReturnToFirmware(HalQuickRebootRoutine);
}

static void tmnxIgrAfterInput(void)
{
    if (!init || !alive)
        return;
#ifdef TMNX_LOCAL_COOP
    _Static_assert(TMNX_LOCAL_SEATS == TMNX_IGR_NPAD, "IGR uses existing owners only");
    SDL_GameController *const *owners = pads;
    const unsigned count = TMNX_LOCAL_SEATS;
#else
    SDL_GameController *const owners[] = {ctl};
    const unsigned count = 1;
#endif
    unsigned held;
    unsigned seat = tmnxIgrReadChord(owners, count, &held);
    bool first = false;
    if (tmnxIgrPendingSeat) {
        unsigned i = tmnxIgrPendingSeat - 1;
        if (!(held & (1u << i)) || tmnxIgrPads[i].instance != tmnxIgrPendingInstance)
            tmnxIgrPendingSeat = 0;
        else if ((Uint32)(SDL_GetTicks() - tmnxIgrPendingSince) >= 500u) {
            tmnxIgrPendingSeat = 0;
            trace("igr", "preflight still busy; release and retry");
        }
    }
    if (!tmnxIgrPendingSeat && seat) {
        tmnxIgrPendingSeat = seat;
        tmnxIgrPendingInstance = tmnxIgrPads[seat - 1].instance;
        tmnxIgrPendingSince = SDL_GetTicks();
        first = true;
        trace("igr", "controller chord accepted for preflight");
    }
    if (!tmnxIgrPendingSeat)
        return;

    /* Queued work finishes in the normal live game. Do not touch hardware,
     * store data or close an owner while waiting/refusing a save preflight. */
    TmnxIgrSaveGate save = tmnxIgrSavePreflight();
    if (tmnxIgrAuxSaveFailed || save == TMNX_IGR_SAVE_FAILED) {
        tmnxIgrPendingSeat = 0;
        trace("igr refused", "an existing save reported failure or exhausted identity");
        return;
    }
    if (save == TMNX_IGR_SAVE_PENDING) {
        if (first) trace("igr", "existing save not yet complete; title stays live");
        return;
    }

    if (!CURRENT_XBE_HEADER->CertificateHeader || !tmnxAc97IgrPreflight()) {
        tmnxIgrPendingSeat = 0;
        trace("igr refused", "launch record or analog audio ownership unavailable");
        return;
    }
    const DWORD title = CURRENT_XBE_HEADER->CertificateHeader->TitleID;
    PLAUNCH_DATA_PAGE existing = LaunchDataPage;
    PLAUNCH_DATA_PAGE page = existing ? existing : MmAllocateContiguousMemory(TMNX_IGR_PAGE);
    if (!page) {
        tmnxIgrPendingSeat = 0;
        trace("igr refused", "no contiguous dashboard launch page");
        return;
    }
    if (LaunchDataPage != existing || !tmnxSdlIgrTryFreeze()) {
        if (!existing && LaunchDataPage != page) MmFreeContiguousMemory(page);
        if (first) trace("igr", "native descriptor publisher busy; title stays live");
        return;
    }

    tmnxIgrPendingSeat = 0;
    trace("igr", "native publisher frozen; resetting analog and digital DMA");
    if (!tmnxAc97IgrStop()) {
        if (!existing && LaunchDataPage != page) MmFreeContiguousMemory(page);
        /* Cannot safely restart a partially reset DMA ring. The ordinary
         * input, rendering and game continue; the mixer is now scratch-only. */
        trace("igr refused", "DMA reset unverified; title stays live without new DMA submissions");
        return;
    }
    trace("igr", "DMA reset complete; stopping rumble");
    for (unsigned i = 0; i < count; ++i)
        if (owners[i] && SDL_GameControllerGetAttached(owners[i]))
            (void)SDL_GameControllerRumble(owners[i], 0, 0, 0);
    trace("igr", "publishing Dashboard launch record");
    tmnxIgrLaunch(page, title);
}
