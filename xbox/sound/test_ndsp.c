/* SPDX-License-Identifier: GPL-3.0-or-later */
#define TMNX_NDSP_TEST 1
#include "ndsp_xbox.c"
#include <assert.h>
#include <time.h>

static void fmt(int ch, float rate, bool poly)
{
    ndspChnReset(ch);
    ndspChnSetInterp(ch, poly ? NDSP_INTERP_POLYPHASE : -1);
    ndspChnSetRate(ch, rate);
}

static ndspWaveBuf wave(uint8_t *bytes, unsigned samples, ndspAdpcmData *ctx, bool loop)
{
    return (ndspWaveBuf){.data_adpcm = bytes, .nsamples = samples, .adpcm_data = ctx, .looping = loop};
}

static void known_decoder(void)
{
    const uint8_t data[] = {0x13, 0x17, 0x8f, 0x02, 0x45, 0xab, 0xcd, 0x69};
    const int16_t coefs[] = {0, 0, 1024, 512, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    /* Independent signed-nibble and fractional predictor arithmetic, with a non-zero initial history;
     * calculate as floor(8*d + .5*h0 + .25*h1 + .5). The negative half rounds up, not towards zero. */
    const int16_t expect[] = {106, 166, 46, 57, 40, 50, 67, 86, 12, -12, -35, -44, 17, -58};
    int16_t h0 = 227, h1 = -61;
    for (unsigned i = 0; i < 14; ++i) {
        int16_t out = decode_sample(data, i, data[0], coefs, h0, h1);
        if (out != expect[i]) {
            fprintf(stderr, "predictor vector[%u] actual=%d expected=%d\n", i, out, expect[i]);
            abort();
        }
        h1 = h0;
        h0 = out;
    }
    const uint8_t excess[] = {0x0f, 0x87};
    assert(decode_sample(excess, 0, excess[0], coefs, 0, 0) == INT16_MIN);
    assert(decode_sample(excess, 1, excess[0], coefs, 0, 0) == INT16_MAX);
}

static void stream_continuity(void)
{
    ndspInit();
    fmt(2, OUT_HZ, false);
    uint16_t coefs[16] = {0, 0, 2048, 0};
    ndspChnSetAdpcmCoefs(2, coefs);
    uint8_t a[8] = {0x10, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11}; /* adds one each time */
    uint8_t b[8] = {0x10, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff}; /* subtracts one each time */
    ndspAdpcmData history = {0x10, -20, 31};
    ndspWaveBuf first = wave(a, 14, &history, false), second = wave(b, 3, NULL, false);
    ndspChnWaveBufAdd(2, &first);
    ndspChnWaveBufAdd(2, &second);
    assert(first.status == NDSP_WBUF_QUEUED && second.status == NDSP_WBUF_QUEUED);
    int16_t out[40];
    render_stereo(out, 17);
    for (int i = 0; i < 17; ++i) {
        int expected = i < 14 ? -19 + i : -7 - (i - 14);
        assert(out[i * 2] == expected && out[i * 2 + 1] == expected);
    }
    assert(first.status == NDSP_WBUF_DONE && second.status == NDSP_WBUF_DONE);
    assert(!ndspChnIsPlaying(2));
    ndspExit();
}

static void loop_pitch_pan_pause(void)
{
    ndspInit();
    fmt(5, OUT_HZ * 0.5f, false);
    uint16_t coefs[16] = {0, 0, 2048, 0};
    ndspChnSetAdpcmCoefs(5, coefs);
    float left[12] = {.5f, 0};
    ndspChnSetMix(5, left);
    uint8_t bytes[8] = {0x11, 0x27};
    ndspAdpcmData history = {0x11, 4, 1};
    ndspWaveBuf b = wave(bytes, 2, &history, true);
    ndspChnWaveBufAdd(5, &b);
    int16_t out[12];
    render_stereo(out, 6);
    for (int f = 0; f < 6; ++f) {
        assert(out[2 * f] == (f >= 2 && f < 4 ? 11 : 4));
        assert(out[2 * f + 1] == 0);
    }
    ndspChnSetPaused(5, true);
    render_stereo(out, 6);
    for (int i = 0; i < 12; ++i) assert(!out[i]);
    assert(b.status == NDSP_WBUF_PLAYING && ndspChnIsPlaying(5));
    ndspChnSetPaused(5, false);
    render_stereo(out, 2);
    assert(out[0] == 11 && out[2] == 11);
    ndspSetMasterVol(0.f);
    render_stereo(out, 6);
    for (int i = 0; i < 12; ++i) assert(!out[i]);
    ndspChnWaveBufClear(5);
    assert(b.status == NDSP_WBUF_DONE && !ndspChnIsPlaying(5));
    ndspExit();
}

static void stereo_queue_gap(void)
{
    ndspInit();
    const float l[12] = {1, 0}, r[12] = {0, 1};
    fmt(0, 32728, true); fmt(1, 32728, true);
    ndspChnSetMix(0, l); ndspChnSetMix(1, r);
    /* Both music channels stay phase-aligned when a callback lands between their submit calls. */
    uint8_t la[8] = {0x0b, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77};
    uint8_t rb[8] = {0x0b, 0x99, 0x99, 0x99, 0x99, 0x99, 0x99, 0x99};
    ndspWaveBuf x = wave(la, 14, NULL, false), y = wave(rb, 14, NULL, false);
    int16_t out[64];
    ndspChnWaveBufAdd(0, &x);
    render_stereo(out, 32);
    assert(x.status == NDSP_WBUF_QUEUED);
    for (int k = 0; k < 64; k++) assert(!out[k]);
    ndspChnWaveBufAdd(1, &y);
    render_stereo(out, 22);
    assert(x.status == NDSP_WBUF_DONE && y.status == NDSP_WBUF_DONE);
    /* Submit the next left block while the first block's stereo FIR tail still
     * exists. The callback must not consume the next left before its right. */
    ndspChnWaveBufAdd(0, &x);
    render_stereo(out + 44, 10);
    assert(x.status == NDSP_WBUF_QUEUED);
    int audible = 0;
    for (int k = 0; k < 32; k++) {
        assert(abs(out[k * 2] + out[k * 2 + 1]) <= 1); /* round-half-up */
        audible |= out[k * 2] != 0 && out[k * 2 + 1] != 0;
    }
    assert(audible && x.status == NDSP_WBUF_QUEUED && y.status == NDSP_WBUF_DONE);
    ndspChnWaveBufAdd(1, &y);
    render_stereo(out, 32);
    for (int k = 0; k < 32; k++) assert(abs(out[k * 2] + out[k * 2 + 1]) <= 1);
    assert(x.status == NDSP_WBUF_DONE && y.status == NDSP_WBUF_DONE);
    assert(!ndspChnIsPlaying(0) && !ndspChnIsPlaying(1));
    ndspExit();
}

static void timing_and_tail(void)
{
    ndspInit();
    fmt(2, 32728, true);
    uint8_t bytes[(32728 + 13) / 14 * 8];
    for (unsigned i = 0; i < sizeof(bytes); ++i) bytes[i] = i % 8 ? 0x77 : 0x09;
    ndspWaveBuf b = wave(bytes, 32728, NULL, false);
    ndspChnWaveBufAdd(2, &b);
    int16_t out[512];
    unsigned at = 0;
    while (ndspChnIsPlaying(2) && at < 49000) {
        render_stereo(out, 1);
        at++;
    }
    assert(b.status == NDSP_WBUF_DONE && at >= 48000 && at < 48015);
    TmnxAudioStats snap;
    tmnxAudioSnapshot(&snap);
    assert(snap.frames == at && snap.audible_frames > 47800 && !snap.clipped_frames);
    ndspExit();
}

static void full_load(void)
{
    ndspInit();
    uint8_t bytes[8] = {0x0c, 0x77, 0xaa, 0x90, 0x78, 0xff, 0xbc, 0x96};
    ndspWaveBuf buffs[24];
    for (int i = 0; i < 24; ++i) {
        fmt(i, (float)(32728 + i * 300), true);
        buffs[i] = wave(bytes, 14, NULL, true);
        ndspChnWaveBufAdd(i, &buffs[i]);
    }
    int16_t out[2048];
    clock_t start = clock();
    for (int i = 0; i < 400; ++i) render_stereo(out, 1024);
    double ms = (double)(clock() - start) * 1000.0 / CLOCKS_PER_SEC / 400.0;
    TmnxAudioStats x;
    tmnxAudioSnapshot(&x);
    printf("Host benchmark: %u voices; %u x 1,024 frames; %.3f ms/callback average; %llu non-silent frames\n",
        x.peak_voices, x.callbacks, ms, (unsigned long long)x.audible_frames);
    assert(x.peak_voices == 24 && x.audible_frames > 400000 && x.clipped_frames && !x.rejected_buffers);
    ndspExit();
}

/* Decode containers from the upstream encoder, raw LE PCM on stdout. */
static int decode_file(const char *path, int16_t h0, int16_t h1)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 1;
    int16_t coefs[16];
    uint8_t frame[8];
    for (unsigned i = 0; i < 16; i++) {
        int lo = fgetc(f), hi = fgetc(f);
        if (lo < 0 || hi < 0) return 1;
        coefs[i] = (int16_t)(lo | hi << 8);
    }
    size_t n;
    while ((n = fread(frame, 1, 8, f)) != 0) {
        if (n != 8) return 1;
        for (unsigned i = 0; i < 14; ++i) {
            int16_t out = decode_sample(frame, i, frame[0], coefs, h0, h1);
            putchar((uint16_t)out & 255);
            putchar((uint16_t)out >> 8);
            h1 = h0;
            h0 = out;
        }
    }
    fclose(f);
    return ferror(stdout);
}

static void stereo_effect_callback_boundary(void)
{
    const float hard_l[12] = {1.f, 0.f}, hard_r[12] = {0.f, 1.f};
    uint8_t lbytes[8] = {0x0a, 0x12, 0x34, 0x56, 0x71, 0x23, 0x45, 0x67};
    uint8_t rbytes[8] = {0x0a, 0xfe, 0xdc, 0xba, 0x9f, 0xed, 0xcb, 0xa9};
    int16_t out[2048];
    for (int fixed = 0; fixed <= 1; ++fixed) {
        ndspInit();
        fmt(2, 32728.f, true);
        fmt(3, 32728.f, true);
        ndspChnSetMix(2, hard_l);
        ndspChnSetMix(3, hard_r);
        ndspWaveBuf left = wave(lbytes, 14, NULL, false), right = wave(rbytes, 14, NULL, false);
        if (!fixed) {
            /* Legacy schedule, forced callback between the two submits. */
            ndspChnWaveBufAdd(2, &left);
        } else {
            assert(tmnxAudioQueueSfxPair(2, &left, 3, &right));
            assert(!tmnxAudioQueueSfxPair(2, &left, 3, &right));
            assert(left.status == NDSP_WBUF_QUEUED && right.status == NDSP_WBUF_QUEUED);
        }
        render_stereo(out, 1024);
        unsigned nonzero_l = 0, nonzero_r = 0;
        for (unsigned i = 0; i < 1024; ++i) {
            nonzero_l += out[2*i] != 0;
            nonzero_r += out[2*i+1] != 0;
            if (fixed) assert(abs(out[2*i] + out[2*i+1]) <= 1);
        }
        assert(nonzero_l > 0 && left.status == NDSP_WBUF_DONE);
        if (!fixed) {
            assert(!nonzero_r && right.status == NDSP_WBUF_FREE);
            ndspChnWaveBufAdd(3, &right);
            render_stereo(out, 1024);
            nonzero_r = 0;
            for (unsigned i = 0; i < 1024; ++i) {
                assert(!out[2*i]);
                nonzero_r += out[2*i+1] != 0;
            }
            assert(nonzero_r > 0);
        } else {
            assert(nonzero_r > 0);
        }
        assert(right.status == NDSP_WBUF_DONE);
        ndspExit();
    }
}

int main(int argc, char **argv)
{
    if (argc == 4) return decode_file(argv[1], atoi(argv[2]), atoi(argv[3]));
    known_decoder(); stream_continuity(); loop_pitch_pan_pause(); stereo_queue_gap(); stereo_effect_callback_boundary(); timing_and_tail(); full_load();
    puts("PASS: ADPCM predictor/nibble/clipping, context reset and continuity, queued status, pitch/loops, pause/mute, phase-aligned stereo music/SFX and resampler clock.");
    return 0;
}
