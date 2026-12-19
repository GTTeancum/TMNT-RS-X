/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_STAGE_ASSETS_H
#define TMNX_STAGE_ASSETS_H

/* The same staged C sources also serve the native 4P runner. Keep their
 * original loose-host stdio, but no fallback from a console ZIP member to a
 * native FILE. Settings, saves and non-asset diagnostics are not redirected. */
#include <stdio.h>
#ifdef TMNX_XBOX
#include "tmnx_assets.h"
typedef TmnxAssetFile TmnxStageAsset;
#define TMNX_STAGE_PATH_CAP TMNX_ASSET_PATH_CAP
#define tmnxStageOpen  tmnxAssetOpen
#define tmnxStageRead  tmnxAssetRead
#define tmnxStageSeek  tmnxAssetSeek
#define tmnxStageTell  tmnxAssetTell
#define tmnxStageClose tmnxAssetClose
static inline void tmnxStageStreamDirect(TmnxStageAsset *f) { (void)f; }
#else
typedef FILE TmnxStageAsset;
#define TMNX_STAGE_PATH_CAP 256
static inline TmnxStageAsset *tmnxStageOpen(const char *path) { return fopen(path, "rb"); }
#define tmnxStageRead  fread
#define tmnxStageSeek  fseek
#define tmnxStageTell  ftell
#define tmnxStageClose fclose
static inline void tmnxStageStreamDirect(TmnxStageAsset *f) { (void)setvbuf(f, NULL, _IONBF, 0); }
#endif

#endif
