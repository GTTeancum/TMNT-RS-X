/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <hal/debug.h>
#include <hal/video.h>
#include <windows.h>
#include "install-check.h"
#include "tmnx_paths.h"

int tmnxGameMain(void);

int main(void)
{
    const char *file = NULL;
    TmnxAssetsMountResult mount = tmnxAssetsMount();
    TmnxInstallResult status = TMNX_INSTALL_UNREADABLE;
    if (mount == TMNX_ASSETS_OK) {
        status = tmnxCheckInstall(TMN_DATA_ROOT, &file);
        if (status == TMNX_INSTALL_OK)
            return tmnxGameMain();
        /* Still on the sole boot thread; the six-file check closed its view.
           Let the invalid bundle be replaced without leaving it open. */
        tmnxAssetsDiscardFailedPreflight();
    }

    /* The game has not initialized its display or save storage on this path. */
    if (!XVideoSetMode(640, 480, 32, 0)) {
        for (;;) Sleep(1000);
    }
    debugClearScreen();
    debugPrint("TMNT: Installation error\n\n");
    if (mount == TMNX_ASSETS_OK) {
        debugPrint("%s in assets.zip:\n%s\n\n",
                   status == TMNX_INSTALL_INVALID ? "Invalid game data" : "Missing or unreadable game data",
                   file ? file : "(required game data)");
    } else if (mount == TMNX_ASSETS_FORMAT) {
        debugPrint("Wrong or damaged ZIP format:\n%s\n\n", TMNX_ASSET_ZIP);
    } else if (mount == TMNX_ASSETS_MEMORY) {
        debugPrint("Not enough memory to index:\n%s\n\n", TMNX_ASSET_ZIP);
    } else {
        debugPrint("Cannot open or read:\n%s\n\n", TMNX_ASSET_ZIP);
    }
    debugPrint("Create the stored ZIP from your own game data\nwith the Xbox asset installer.\n");
    debugPrint("Keep default.xbe at the game folder root.\n");
    debugPrint("Put assets.zip in its TMNT subfolder.\n");
    debugPrint("Do not extract it. No save data was changed.\n");
    for (;;)
        Sleep(1000);
}
