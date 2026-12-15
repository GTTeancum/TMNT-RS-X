// SPDX-License-Identifier: GPL-3.0-or-later
/* Compile-time contract for the pinned Xbox SDL source. No linked test object. */
#include "SDL_internal.h"
#include "SDL_atomic.h"
#include "SDL_stdinc.h"
#include "SDL_audio.h"
#include "SDL_sysaudio.h"
#include <stddef.h>
_Static_assert(sizeof(int)==4 && sizeof(void*)==4,"32-bit retail Xbox ABI");
_Static_assert(_Alignof(SDL_atomic_t)==4 && sizeof(SDL_atomic_t)==4 && offsetof(SDL_atomic_t,value)==0,"natural integer atomic");
_Static_assert(sizeof(SDL_SpinLock)==4 && _Alignof(void*)==4,"natural pointer and spin storage");
_Static_assert(__atomic_always_lock_free(4,0),"target must implement native 32-bit atomic operations");
#define ALIGN_AUDIO_FIELD(f) _Static_assert(offsetof(SDL_AudioDevice,f)%4==0 && sizeof(((SDL_AudioDevice*)0)->f)==4,"misaligned SDL device " #f)
ALIGN_AUDIO_FIELD(shutdown);ALIGN_AUDIO_FIELD(paused);ALIGN_AUDIO_FIELD(enabled);
