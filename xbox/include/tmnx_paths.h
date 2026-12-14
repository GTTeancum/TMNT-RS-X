#pragma once
/* Art and authored data are read-only. Saved games/settings go to Xbox save storage, not the disc. */
#ifdef TMNX_XBOX
#define TMN_DATA_ROOT "D:\\TMN3DS\\"
#define TMNX_SAVE_ROOT "U:\\"
#else
#define TMN_DATA_ROOT "TMN3DS/"
#define TMNX_SAVE_ROOT "saves/"
#endif
