/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TMNX_ASSET_ROOT "D:\\TMNT"
#define TMNX_ASSET_ZIP  TMNX_ASSET_ROOT "\\assets.zip"
enum { TMNX_ASSET_NAME_MAX = 255 };
#define TMNX_ASSET_PATH_CAP (sizeof(TMNX_ASSET_ROOT) + TMNX_ASSET_NAME_MAX + 1u)

typedef enum {
    TMNX_ASSETS_OK,
    TMNX_ASSETS_UNREADABLE,
    TMNX_ASSETS_FORMAT,
    TMNX_ASSETS_MEMORY
} TmnxAssetsMountResult;

typedef struct TmnxAssetFile TmnxAssetFile;
typedef struct TmnxAssetDir TmnxAssetDir;

typedef struct {
    uint32_t size;
    bool directory;
} TmnxAssetInfo;

typedef struct {
    char name[TMNX_ASSET_NAME_MAX + 1];                 /* Original spelling, no parent prefix. */
    bool directory;
} TmnxAssetDirEntry;

/* Mount on the sole boot thread, before save setup or any asset worker. The
 * published index is immutable until process exit. Discard is only for a failed
 * preflight, on that same thread after all preflight views have closed. There
 * is deliberately no remount API for title/menu/game transitions. */
TmnxAssetsMountResult tmnxAssetsMount(void);
void tmnxAssetsDiscardFailedPreflight(void);

/* Recognizes the virtual absolute subtree without normalizing away any dots.
 * A path inside it must never fall through to loose native asset reads. */
bool tmnxAssetsOwnsPath(const char *path);

/* Read-only, independent per-open cursors, no synthetic FILE* or global I/O
 * lock. Use one owner at a time for a given view (ownership may be handed to
 * the existing video/music worker); different views can run concurrently.
 * Read returns complete item count, including fread's partial-tail behavior.
 * Seek is bounded to [0, member length] and never touches the native cursor.
 * Text helpers return raw bytes (no CR/LF translation). */
TmnxAssetFile *tmnxAssetOpen(const char *path);
size_t tmnxAssetRead(void *dst, size_t bytes, size_t count, TmnxAssetFile *view);
int tmnxAssetSeek(TmnxAssetFile *view, long offset, int whence);
long tmnxAssetTell(TmnxAssetFile *view);
int tmnxAssetGetc(TmnxAssetFile *view);
char *tmnxAssetGets(char *dst, int cap, TmnxAssetFile *view);
int tmnxAssetError(const TmnxAssetFile *view);
int tmnxAssetClose(TmnxAssetFile *view);

/* These see only archive members and implicit directories. Empty input
 * directories were not written by the installer. Iteration has no "."/"..". */
int tmnxAssetStat(const char *path, TmnxAssetInfo *info);
TmnxAssetDir *tmnxAssetDirOpen(const char *path);
int tmnxAssetDirNext(TmnxAssetDir *dir, TmnxAssetDirEntry *entry); /* 1/0/-1 */
int tmnxAssetDirClose(TmnxAssetDir *dir);
