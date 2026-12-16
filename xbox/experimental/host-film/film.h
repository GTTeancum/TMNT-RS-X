/* SPDX-License-Identifier: GPL-3.0-or-later
 * Private host app-submission recorder. No game/audio/timing defaults. */
#ifndef TMH_FILM_H
#define TMH_FILM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
bool tmfilmInit(void);
void tmfilmStop(void);
void tmfilmVideo(const uint32_t *rgba,unsigned w,unsigned h,unsigned pitch);
void tmfilmAudio(const void *pcm,size_t bytes);
void tmfilmAudioFormat(int hz,unsigned channels,unsigned sdl_fmt,unsigned block);
void tmfilmHold(bool hold);
void tmfilmContext(unsigned kind,int stage,int gate,int wave,unsigned live,unsigned enemies,
                   int hp,unsigned frame,unsigned present);
#endif
