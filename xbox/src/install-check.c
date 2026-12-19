/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "install-check.h"
#include "stage_format.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Host fixture stays on real stdio. Xbox preflight uses the same bounded
 * member reads as the game, not a native fopen on a virtual asset path. */
#ifdef TMNX_XBOX
#include "tmnx_assets.h"
typedef TmnxAssetFile InstallFile;
#define openInstall tmnxAssetOpen
#define getInstallLine tmnxAssetGets
#define getInstallByte tmnxAssetGetc
#define readInstall tmnxAssetRead
#define seekInstall tmnxAssetSeek
#define tellInstall tmnxAssetTell
#define errorInstall tmnxAssetError
#define closeInstall tmnxAssetClose
#else
typedef FILE InstallFile;
#define openInstall(path) fopen((path), "rb")
#define getInstallLine fgets
#define getInstallByte fgetc
#define readInstall fread
#define seekInstall fseek
#define tellInstall ftell
#define errorInstall ferror
#define closeInstall fclose
#endif

enum { FRONTEND, MENU, WORLD, WAYPOINTS };
static const struct { const char *path; int kind; } required[] = {
    { "menu/Frontend.txt", FRONTEND },
    { "menu/MainMenu.mnu", MENU },
    { "menu/CharacterSelect.mnu", MENU },
    { "stage/WorldMap.stg", WORLD },
    { "worldmap.txt", WAYPOINTS },
    { "menu/WorldMap.mnu", MENU }
};

static uint32_t le32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static bool checkFrontend(InstallFile *stream)
{
    char line[512];
    bool strings = false, characters = false;
    while (getInstallLine(line, sizeof(line), stream)) {
        strings |= !strncmp(line, "string\t", 7);
        characters |= !strncmp(line, "character\t", 10);
        if (strings && characters)
            return true;
    }
    return false;
}

/* The shared map loader requires at least one W record with 16 fields.
 * This is only a structural check; the shared loader still owns the data. */
static bool checkWaypoints(InstallFile *stream)
{
    int c = getInstallByte(stream);
    while (c != EOF) {
        bool waypoint = c == 'W' && (c = getInstallByte(stream)) == '\t';
        unsigned tabs = waypoint ? 1 : 0;
        while (c != EOF && c != '\n') {
            c = getInstallByte(stream);
            if (waypoint && c == '\t' && ++tabs == 15)
                return true;
        }
        if (c == EOF)
            break;
        c = getInstallByte(stream);
    }
    return false;
}

static bool checkBinary(InstallFile *stream, int kind)
{
    unsigned char h[sizeof(TstgHeader)];
    if (kind == WORLD)
        return readInstall(h, 1, sizeof(h), stream) == sizeof(h) &&
               le32(h) == TSTG_MAGIC && (le32(h + 4) & 0xffffu) == TSTG_VERSION;
    if (readInstall(h, 1, 8, stream) != 8 || memcmp(h, "TMNU", 4))
        return false;
    uint32_t controls = le32(h + 4);
    /* MenuControlData is 252 bytes per the shared format and pack_menu.py.
     * Divide the available length before comparing to avoid count overflow. */
    if (seekInstall(stream, 0, SEEK_END))
        return false;
    long size = tellInstall(stream);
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
        InstallFile *stream = openInstall(path);
        if (!stream)
            return TMNX_INSTALL_UNREADABLE;
        int kind = required[i].kind;
        bool valid = kind == FRONTEND ? checkFrontend(stream)
                   : kind == WAYPOINTS ? checkWaypoints(stream)
                   : checkBinary(stream, kind);
        bool ioError = errorInstall(stream);
        if (closeInstall(stream) || ioError)
            return TMNX_INSTALL_UNREADABLE;
        if (!valid)
            return TMNX_INSTALL_INVALID;
    }
    *file = NULL;
    return TMNX_INSTALL_OK;
}
