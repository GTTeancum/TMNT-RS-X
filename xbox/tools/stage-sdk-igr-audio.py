#!/usr/bin/env python3
"""Compose IGR-only descriptor publisher ownership after the pinned analog adapter."""
from pathlib import Path
import sys

stage = Path(sys.argv[1])
hal = stage / "hal_audio_release.c"
sdl = stage / "sdl_xbox_audio_release.c"

def swap(text, old, new):
    if text.count(old) != 1:
        raise SystemExit("IGR adapter anchor changed: " + old[:90])
    return text.replace(old, new, 1)

s = sdl.read_text()
s = swap(s, "static int tmnxPublished = -1;", """static int tmnxPublished = -1;
/* SDL calls PlayDevice OUTSIDE the mixer lock. Claim only this native
 * publisher. No hold while the mixer produces audio or waits on DMA. */
enum { TMNX_PUBLISH_IDLE, TMNX_PUBLISH_ACTIVE, TMNX_PUBLISH_IGR };
static SDL_atomic_t tmnxPublishOwner;
int tmnxSdlIgrTryFreeze(void)
{
    /* Main/IGR owner only. Existing IGR state is for an explicit retry
     * after a failed channel reset; it never reopens hardware implicitly. */
    return SDL_AtomicCAS(&tmnxPublishOwner, TMNX_PUBLISH_IDLE, TMNX_PUBLISH_IGR) ||
           SDL_AtomicGet(&tmnxPublishOwner) == TMNX_PUBLISH_IGR;
}""")
s = swap(s, "XBOXAUDIO_OpenDevice(_THIS, void *handle, const char *devname, int iscapture)\n{",
            """XBOXAUDIO_OpenDevice(_THIS, void *handle, const char *devname, int iscapture)
{
    if (SDL_AtomicGet(&tmnxPublishOwner) == TMNX_PUBLISH_IGR)
        return SDL_SetError("Dashboard stop retained native Xbox audio ownership");""")
s = swap(s, "    while (!SDL_AtomicGet(&_this->shutdown)) {",
            """    while (!SDL_AtomicGet(&_this->shutdown) &&
           SDL_AtomicGet(&tmnxPublishOwner) != TMNX_PUBLISH_IGR) {""")
s = swap(s, "    return _this->hidden->buffers[_this->hidden->next_buffer];",
            """    /* SDL uses its owned scratch buffer and continues updating software
       voices when NULL. Do not zero/free a retained SDL DMA sample buffer. */
    if (SDL_AtomicGet(&tmnxPublishOwner) == TMNX_PUBLISH_IGR)
        return NULL;
    return _this->hidden->buffers[_this->hidden->next_buffer];""")
s = swap(s, "XBOXAUDIO_PlayDevice(_THIS)\n{", "XBOXAUDIO_PublishDevice(_THIS)\n{")
s = swap(s, "static int\nXBOXAUDIO_Init(", """static void
XBOXAUDIO_PlayDevice(_THIS)
{
    if (!SDL_AtomicCAS(&tmnxPublishOwner, TMNX_PUBLISH_IDLE, TMNX_PUBLISH_ACTIVE))
        return;
    XBOXAUDIO_PublishDevice(_this);
    SDL_AtomicSet(&tmnxPublishOwner, TMNX_PUBLISH_IDLE);
}

static int
XBOXAUDIO_Init(""")
sdl.write_text(s)
hal.write_text(hal.read_text() + '\n#include "tmnx-igr-ac97.inl"\n')
