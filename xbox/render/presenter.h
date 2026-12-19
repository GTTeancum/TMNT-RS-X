/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_PRESENTER_H
#define TMNX_PRESENTER_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#ifdef TMNX_FIXED_SCANOUT_ROWS
#include "rows.inl"
#endif

enum { TMNX_OUT_W = 640, TMNX_OUT_H = 480, TMNX_SCREEN_LIMIT = 2048 };
typedef struct {
    unsigned x, y, w, h, src_w, src_h;
    bool wide, fitted_wide;
    uint16_t col[TMNX_OUT_W], row[TMNX_OUT_H];
    uint32_t line[TMNX_OUT_W];
} TmnxScanout;

/* Centered nearest sampling (destination texel center), precomputed on any
   source-size or output-aspect change. Values are logical AABBGGRR in RGBA byte order. */
static inline uint32_t tmnxScanoutXrgb(uint32_t rgba)
{
    return 0xff000000u | (rgba & 0x0000ff00u) |
           ((rgba & 0x00ff0000u) >> 16) | ((rgba & 0x000000ffu) << 16);
}
static inline bool tmnxScanoutFit(TmnxScanout *s, unsigned w, unsigned h)
{
    if (!s || !w || !h || w > TMNX_SCREEN_LIMIT || h > TMNX_SCREEN_LIMIT) return false;
    if (s->src_w == w && s->src_h == h && s->fitted_wide == s->wide) return true;
    s->src_w = w;
    s->src_h = h;
    s->fitted_wide = s->wide;

    /* The 640x480 raster is square-pixel at 4:3. At anamorphic 16:9
       its displayed pixels are 4:3, so fit in physical, not raster, space. */
    const unsigned par_x = s->wide ? 4u : 1u;
    const unsigned par_y = s->wide ? 3u : 1u;
    s->w = TMNX_OUT_W;
    s->h = TMNX_OUT_W * h * par_x / (w * par_y);
    if (s->h > TMNX_OUT_H) {
        s->h = TMNX_OUT_H;
        s->w = TMNX_OUT_H * w * par_y / (h * par_x);
    }
    if (!s->w || !s->h) {
        s->src_w = s->src_h = 0;
        return false;
    }
    s->x = (TMNX_OUT_W - s->w) / 2;
    s->y = (TMNX_OUT_H - s->h) / 2;
    for (unsigned x = 0; x < s->w; ++x) s->col[x] = (2*x + 1)*w/(2*s->w);
    for (unsigned y = 0; y < s->h; ++y) s->row[y] = (2*y + 1)*h/(2*s->h);
    return true;
}

/* Bars are initialized at video start and redrawn on changes in geometry.
   dst_pitch and src_pitch are in PIXELS. The non-WC scratch line permits
   repeated scale rows without reading back write-combined GPU memory. */
static inline bool tmnxScanoutBlit(TmnxScanout *s, uint32_t *dst, unsigned dst_pitch,
                                  const uint32_t *src, unsigned src_pitch,
                                  unsigned w, unsigned h, bool clear_bars)
{
    if (!s || !dst || !src || dst_pitch < TMNX_OUT_W ||
        dst_pitch > UINT32_MAX / sizeof(*dst) / TMNX_OUT_H ||
        src_pitch < w || (h && src_pitch > UINT32_MAX / sizeof(*src) / h)) return false;
    bool fit_changed = s->src_w != w || s->src_h != h || s->fitted_wide != s->wide;
    if (!tmnxScanoutFit(s, w, h)) return false;
    if (clear_bars || fit_changed) {
        for (unsigned y = 0; y < TMNX_OUT_H; ++y)
            if (y < s->y || y >= s->y + s->h) {
                uint32_t *d = dst + (size_t)y * dst_pitch;
                for (unsigned x = 0; x < TMNX_OUT_W; ++x) d[x] = 0xff000000u;
            } else if (s->w != TMNX_OUT_W) {
                uint32_t *d = dst + (size_t)y * dst_pitch;
                for (unsigned x = 0; x < s->x; ++x) d[x] = 0xff000000u;
                for (unsigned x = s->x + s->w; x < TMNX_OUT_W; ++x) d[x] = 0xff000000u;
            }
    }
#ifdef TMNX_FIXED_SCANOUT_ROWS
    /* Only canonical authored 400x240 -> 640/600 scanout fits.
       Keep the original maps for the bars, vertical reads and fallback. */
    const bool p8 = w == 400 && h == 240 && !s->wide && s->w == 640;
    const bool p3 = w == 400 && h == 240 && s->wide && s->w == 600;
#endif
    unsigned last = UINT32_MAX;
    for (unsigned y = 0; y < s->h; ++y) {
        if (s->row[y] != last) {
            last = s->row[y];
            const uint32_t *p = src + (size_t)last * src_pitch;
#ifdef TMNX_FIXED_SCANOUT_ROWS
            if (p8) tmnxP8Row(s->line,p,80);
            else if (p3) tmnxP3RowSpan(s->line,p,0,400);
            else
#endif
            for (unsigned x = 0; x < s->w; ++x) s->line[x] = tmnxScanoutXrgb(p[s->col[x]]);
        }
        memcpy(dst + (size_t)(y+s->y) * dst_pitch + s->x, s->line, s->w * sizeof(*dst));
    }
    return true;
}
#endif
