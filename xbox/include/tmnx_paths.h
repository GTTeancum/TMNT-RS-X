#pragma once
/* Art/authored data are read-only members, not FATX files. Saves stay native. */
#ifdef TMNX_XBOX
#include "tmnx_assets.h"
#define TMN_DATA_ROOT   TMNX_ASSET_ROOT "\\"
#define TMNX_SAVE_ROOT  "U:\\"
#else
#define TMN_DATA_ROOT "TMN3DS/"
#define TMNX_SAVE_ROOT "saves/"
#endif
