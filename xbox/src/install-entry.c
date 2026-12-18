/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <hal/debug.h>
#include <hal/video.h>
#include <windows.h>
#include "install-check.h"
#include "tmnx_paths.h"

int tmnxGameMain(void);

int main(void)
{
    const char *file;
    TmnxInstallResult status = tmnxCheckInstall(TMN_DATA_ROOT, &file);
    if (status == TMNX_INSTALL_OK)
        return tmnxGameMain();

    /* The game has not initialized its display on this path. */
    if (!XVideoSetMode(640, 480, 32, 0)) {
        for (;;) Sleep(1000);
    }
    debugClearScreen();
    debugPrint("TMNT-RS-X: Installation error\n\n");
    debugPrint("%s:\n%s%s\n\n",
               status == TMNX_INSTALL_INVALID ? "Invalid game data" : "Missing or unreadable game data",
               TMN_DATA_ROOT, file);
    debugPrint("Build data from your own PC copy with TMN3DS Data Builder.\n");
    debugPrint("Pack it for Xbox and put TMN3DS beside default.xbe.\n");
    debugPrint("Then restart the game. No save data was changed.\n");
    for (;;)
        Sleep(1000);
}
