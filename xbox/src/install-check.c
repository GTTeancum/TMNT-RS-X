/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "install-check.h"
#include "stage_format.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { FRONTEND, MENU, WORLD };
static const struct { const char *path; int kind; } required[] = {
    { "menu/Frontend.txt", FRONTEND },
    { "menu/MainMenu.mnu", MENU },
    { "menu/CharacterSelect.mnu", MENU },
    { "stage/WorldMap.stg", WORLD }
};

static uint32_t le32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool checkFrontend(FILE *stream)
{
    char line[512];
    bool strings = false, characters = false;
    while (fgets(line, sizeof(line), stream)) {
        strings |= !strncmp(line, "string\t", 7);
        characters |= !strncmp(line, "character\t", 10);
        if (strings && characters)
            return true;
    }
    return false;
}

static bool checkBinary(FILE *stream, int kind)
{
    unsigned char h[sizeof(TstgHeader)];
    if (kind == WORLD)
        return fread(h, 1, sizeof(h), stream) == sizeof(h) &&
               le32(h) == TSTG_MAGIC && (le32(h + 4) & 0xffffu) == TSTG_VERSION;
    if (fread(h, 1, 8, stream) != 8 || memcmp(h, "TMNU", 4))
        return false;
    uint32_t controls = le32(h + 4);
    /* MenuControlData is 252 bytes per the shared format and pack_menu.py.
     * Divide the available length before comparing to avoid count overflow. */
    if (fseek(stream, 0, SEEK_END))
        return false;
    long size = ftell(stream);
    return size >= 8 && controls > 0 && controls <= (unsigned long)(size - 8) / 252;
}

TmnxInstallResult tmnxCheckInstall(const char *root, const char **file)
{
    *file = NULL;
    for (size_t i = 0; i < sizeof(required) / sizeof(*required); ++i) {
        char path[512];
        *file = required[i].path;
        int len = snprintf(path, sizeof(path), "%s%s", root, *file);
        if (len < 0 || (size_t)len >= sizeof(path))
            return TMNX_INSTALL_UNREADABLE;
#ifdef TMNX_XBOX
        for (char *p = path; *p; ++p)
            if (*p == '/') *p = '\\';
#endif
        FILE *stream = fopen(path, "rb");
        if (!stream)
            return TMNX_INSTALL_UNREADABLE;
        bool valid = required[i].kind == FRONTEND ? checkFrontend(stream)
                                                  : checkBinary(stream, required[i].kind);
        bool ioError = ferror(stream);
        if (fclose(stream) || ioError)
            return TMNX_INSTALL_UNREADABLE;
        if (!valid)
            return TMNX_INSTALL_INVALID;
    }
    *file = NULL;
    return TMNX_INSTALL_OK;
}
