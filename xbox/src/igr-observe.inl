/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Only included by Xbox runtime.c with TMNX_IGR_OBSERVE=1. Main-thread-only;
 * deliberately cannot request app closure, return to firmware or call a
 * worker from the input loop. See IGR-RECOVERY.private.md. */
#include "tmnx-igr-latch.h"

static TmnxIgrLatch igrObserved;

static void tmnxIgrForgetOwner(unsigned seat)
{
    tmnxIgrDetach(&igrObserved, seat);
}

static void tmnxIgrObserveOwners(SDL_GameController *const *owners, unsigned count)
{
    if (!init || igrObserved.requestedSeat)
        return;

    /* Use existing handles after their one normal SDL update. The temporary
     * lock only protects the raw snapshot; do not log, wait or dispatch
     * anything while it is held. No enumeration or new joystick open. */
    SDL_LockJoysticks();
    for (unsigned i = 0; i < count && i < TMNX_IGR_SLOTS; ++i) {
        SDL_GameController *owner = owners[i];
        SDL_Joystick *joy = owner && SDL_GameControllerGetAttached(owner) ?
                           SDL_GameControllerGetJoystick(owner) : NULL;
        if (!joy || SDL_JoystickNumAxes(joy) != 6 || SDL_JoystickNumButtons(joy) != 10) {
            tmnxIgrForgetOwner(i);
            continue;
        }
        const SDL_JoystickID id = SDL_JoystickInstanceID(joy);
        if (id < 0) {
            tmnxIgrForgetOwner(i);
            continue;
        }
        /* Perfect Dark X 46aa1ed: raw LT/RT axes 2/5, Back/Black 6/5.
         * Not SDL's remappable controller aliases or the game's KEY bits. */
        if (tmnxIgrObserve(&igrObserved, i, id,
                           SDL_JoystickGetAxis(joy, 2), SDL_JoystickGetAxis(joy, 5),
                           SDL_JoystickGetButton(joy, 6) != 0,
                           SDL_JoystickGetButton(joy, 5) != 0))
            break;
    }
    SDL_UnlockJoysticks();
    if (igrObserved.requestedSeat) {
        char detail[80];
        snprintf(detail, sizeof(detail), "seat %u: raw chord observed; reboot disabled",
                 igrObserved.requestedSeat);
        trace("igr", detail);
    }
}
