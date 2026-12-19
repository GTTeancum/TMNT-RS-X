/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Keep the game's definitions, pitch, loops, reader and volume logic in upstream audio.c.
 * This is the Nintendo DSP-to-48kHz stereo output adapter, not a new sound engine. */
#include <3ds.h>
#include <stdio.h>
#include <stdatomic.h>
#ifdef TMNX_FRAME_TRACE
#include "tmnx-frame-trace.h"
#endif
#include <string.h>
#include "ndsp_xbox.h"
#ifndef TMNX_NDSP_TEST
#include <SDL.h>
#endif

#define CHANNELS 24
#define OUT_HZ 48000
#define QSIZE 8
#define ONE (1u << 24)
#define GAIN_ONE 4096
#define FIR_TAPS 8
#define FIR_GUARD (FIR_TAPS - 1)
#include "fir.inc"

typedef struct {
    ndspWaveBuf *owner;
    const uint8_t *bytes;
    uint32_t samples;
    ndspAdpcmData state;
    bool set_state, loop;
} Buffer;
typedef struct {
    Buffer queue[QSIZE];
    int read, count;
    uint32_t pos, phase, step;
    int16_t coefs[16], newest, previous;
    int16_t tap[FIR_TAPS * 2];
    uint8_t tail, next, filter;
    bool began, paused, poly, primed;
    int mix_l, mix_r;
} Voice;

static Voice voice[CHANNELS];
static Buffer music_pending[2];
static int master = GAIN_ONE;
static TmnxAudioStats stats;
#ifdef TMNX_FRAME_TRACE
/* Single existing SDL callback producer. Publish lifetime mixed output
 * frames modulo 2^32, not DMA consumption or the music stream's position. */
static uint32_t traceMixedFrames;
_Static_assert(__atomic_always_lock_free(sizeof(traceMixedFrames), 0), "single-word mixer receipt");
uint32_t tmnxFrameTraceMixedFrames(void)
{
    return __atomic_load_n(&traceMixedFrames, __ATOMIC_RELAXED);
}
#endif
/* A scene owns the DSP voices, not the console AC97 endpoint. SDL serializes
 * its callback with this device lock. Neither old buffers nor statistics
 * survive a logical scene close/reopen. */
static bool logical_live;
#ifndef TMNX_NDSP_TEST
static SDL_AudioDeviceID dev;
static bool own_audio;
static Uint16 endpoint_frames;
static unsigned physical_opens;
static void audio_lock(void) { if (dev) SDL_LockAudioDevice(dev); }
static void audio_unlock(void) { if (dev) SDL_UnlockAudioDevice(dev); }
#else
static void audio_lock(void) {}
static void audio_unlock(void) {}
#endif

static int16_t clamp16(int32_t sample)
{
    if (sample > INT16_MAX) return INT16_MAX;
    if (sample < INT16_MIN) return INT16_MIN;
    return (int16_t)sample;
}

static int fixed_gain(float x)
{
    /* Upstream gain is normally <= 1, but content may have boosts. Also reject NaNs. */
    if (!(x >= -8.f && x <= 8.f)) {
        if (x > 8.f) x = 8.f;
        else if (x < -8.f) x = -8.f;
        else x = 0.f;
    }
    return (int)(x * GAIN_ONE);
}

/* The frame layout and rounding agree with upstream tools/dspadpcm/dspadpcm.c.
 * Each buffer restarts at a frame boundary, including every upstream music block.
 * Context is supplied on a loop/intro boundary, omitted for continued streams. */
static int16_t decode_sample(const uint8_t *data, uint32_t at, unsigned header,
                             const int16_t coef[16], int16_t h0, int16_t h1)
{
    unsigned within = at % 14u;
    int nibble = (data[within / 2 + 1] >> (within % 2 ? 0 : 4)) & 15;
    nibble -= (nibble & 8) * 2;
    unsigned pred = (header >> 4) & 7;
    int64_t fixed = ((int64_t)nibble * (1 << ((header & 15) + 11))) + 1024
        + (int64_t)coef[pred * 2] * h0 + (int64_t)coef[pred * 2 + 1] * h1;
    int32_t scaled = (int32_t)(fixed >> 11);
    return clamp16(scaled);
}

static void complete(Voice *v, const Buffer *b)
{
    /* Finish all reads from the caller-owned bytes before publishing DONE. */
    ndspWaveBuf *owner = b->owner;
    v->read = (v->read + 1) % QSIZE;
    --v->count;
    v->began = false;
    v->pos = 0;
    atomic_store_explicit(&owner->status, NDSP_WBUF_DONE, memory_order_release);
}

static bool fetch_sample(Voice *v, int16_t *out)
{
    if (!v->count) return false;
    Buffer *b = &v->queue[v->read];
    if (!v->began) {
        if (b->set_state) {
            v->newest = b->state.history0;
            v->previous = b->state.history1;
        }
        v->began = true;
        atomic_store_explicit(&b->owner->status, NDSP_WBUF_PLAYING, memory_order_release);
    }

    uint32_t at = v->pos++;
    const uint8_t *frame = b->bytes + (at / 14u) * 8u;
    unsigned header = (!at && b->set_state) ? b->state.index : frame[0];
    *out = decode_sample(frame, at, header, v->coefs, v->newest, v->previous);
    v->previous = v->newest;
    v->newest = *out;
    if (v->pos == b->samples) {
        if (b->loop) {
            v->pos = 0;
            v->began = false; /* reapply the optional encoder-provided loop context */
        } else {
            complete(v, b);
        }
    }
    return true;
}

static void push(Voice *v, int16_t s)
{
    v->tap[v->next + FIR_TAPS] = v->tap[v->next] = s;
    v->next = (v->next + 1) & (FIR_TAPS - 1);
}

static int interpolate(const Voice *v)
{
    const int16_t *tap = v->tap + v->next;
    if (!v->poly) return tap[FIR_TAPS - 1];
    const int16_t *w = fir[v->filter][v->phase >> 19];
    int32_t value = 0;
    for (int i = 0; i < FIR_TAPS; i++) value += (int)tap[i] * w[i];
    return (value + 8192) >> 14;
}

static int render_voice(Voice *v)
{
    if (!v->primed) {
        int16_t sample;
        if (!fetch_sample(v, &sample)) return 0;
        v->primed = true;
        v->tail = FIR_GUARD;
        push(v, sample);
    }
    int sample = interpolate(v);
    v->phase += v->step;
    while (v->phase >= ONE) {
        int16_t next;
        v->phase -= ONE;
        if (fetch_sample(v, &next)) {
            v->tail = FIR_GUARD;
        } else {
            next = 0;
            if (!v->poly || !v->tail || --v->tail == 0) {
                memset(v->tap, 0, sizeof(v->tap));
                v->phase = 0;
                v->primed = false;
                break;
            }
        }
        push(v, next);
    }
    return sample;
}

static bool available(const Voice *v) { return v->count || v->primed; }

static void render_stereo(int16_t *samples, unsigned frames)
{
    /* Music sends L and R on dedicated channels in sequential API calls. Do not
     * start one side alone if the audio thread wakes between queueing them. */
    unsigned active[CHANNELS], used = 0;
    if (available(&voice[0]) && available(&voice[1]) && !voice[0].paused && !voice[1].paused) {
        active[used++] = 0;
        active[used++] = 1;
    }
    for (unsigned ch = 2; ch < CHANNELS; ++ch)
        if (available(&voice[ch]) && !voice[ch].paused) active[used++] = ch;

    unsigned audible = 0, clipped = 0;
    for (unsigned i = 0; i < frames; i++) {
        int l = 0, r = 0;
        for (unsigned a = 0; a < used; a++) {
            Voice *v = &voice[active[a]];
            int s = render_voice(v);
            l += (s * v->mix_l) >> 12;
            r += (s * v->mix_r) >> 12;
        }
        /* The master setting is mute/unmute in TMN3DS and can be applied after
         * the sum; use a wide intermediate for arbitrary gain. */
        if (master != GAIN_ONE) {
            l = (int)(((int64_t)l * master) >> 12);
            r = (int)(((int64_t)r * master) >> 12);
        }
        int16_t lc = clamp16(l), rc = clamp16(r);
        audible += lc || rc;
        clipped += l != lc || r != rc;
        *samples++ = lc;
        *samples++ = rc;
    }
    stats.frames += frames;
    stats.audible_frames += audible;
    stats.clipped_frames += clipped;
    ++stats.callbacks;
    if (used > stats.peak_voices) stats.peak_voices = used;
}

#ifndef TMNX_NDSP_TEST
static void SDLCALL sdl_callback(void *userdata, Uint8 *bytes, int len)
{
    (void)userdata;
    if (!logical_live) { memset(bytes, 0, (size_t)len); return; }
    uint64_t start = SDL_GetPerformanceCounter();
    render_stereo((int16_t *)bytes, (unsigned)len / 4u);
    uint64_t elapsed = SDL_GetPerformanceCounter() - start;
    if (elapsed > stats.max_callback_ticks) stats.max_callback_ticks = elapsed;
#ifdef TMNX_FRAME_TRACE
    const uint32_t prior = __atomic_load_n(&traceMixedFrames, __ATOMIC_RELAXED);
    __atomic_store_n(&traceMixedFrames, prior + (unsigned)len / 4u, __ATOMIC_RELAXED);
#endif
}
#endif

static void clear_queue(Voice *v)
{
    if (v == &voice[0] || v == &voice[1]) {
        Buffer *pending = &music_pending[v - voice];
        if (pending->owner) {
            atomic_store_explicit(&pending->owner->status, NDSP_WBUF_DONE, memory_order_release);
            pending->owner = NULL;
        }
    }
    while (v->count) complete(v, &v->queue[v->read]);
    v->read = 0;
    v->phase = 0;
    v->next = v->tail = 0;
    v->primed = false;
    v->newest = v->previous = 0;
    memset(v->tap, 0, sizeof(v->tap));
}

static void reset_voice(Voice *v)
{
    clear_queue(v);
    memset(v, 0, sizeof(*v));
    v->step = (uint32_t)(32728.0 * ONE / OUT_HZ + 0.5);
    v->mix_l = v->mix_r = GAIN_ONE;
    v->poly = true;
}

int ndspInit(void)
{
#ifndef TMNX_NDSP_TEST
    bool first = !dev;
    if (first) {
        own_audio = !(SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO);
        if (own_audio && SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
            fprintf(stderr, "TMNX audio subsystem: %s\n", SDL_GetError());
            own_audio = false;
            return -1;
        }
        SDL_AudioSpec w, got;
        SDL_zero(w);
        w.freq = OUT_HZ;
        w.format = AUDIO_S16SYS;
        w.channels = 2;
        w.samples = 1024;
        w.callback = sdl_callback;
        dev = SDL_OpenAudioDevice(NULL, 0, &w, &got, SDL_AUDIO_ALLOW_SAMPLES_CHANGE);
        if (!dev) {
            fprintf(stderr, "TMNX audio device: %s\n", SDL_GetError());
            if (own_audio) SDL_QuitSubSystem(SDL_INIT_AUDIO);
            own_audio = false;
            return -1;
        }
        endpoint_frames = got.samples;
        ++physical_opens;
    }
#endif
    audio_lock();
    if (logical_live) { audio_unlock(); return 0; }
    for (unsigned c = 0; c < CHANNELS; c++) reset_voice(&voice[c]);
    memset(&stats, 0, sizeof(stats));
    master = GAIN_ONE;
#ifndef TMNX_NDSP_TEST
    stats.callback_frames = endpoint_frames;
    stats.counter_hz = SDL_GetPerformanceFrequency();
    stats.physical_opens = physical_opens;
#endif
    logical_live = true;
    audio_unlock();
#ifndef TMNX_NDSP_TEST
    if (first) SDL_PauseAudioDevice(dev, 0);
#endif
    return 0;
}

void ndspExit(void)
{
    audio_lock();
    if (logical_live) {
        logical_live = false;
        master = 0;
        for (unsigned c = 0; c < CHANNELS; c++) reset_voice(&voice[c]);
    }
    audio_unlock();
}

void tmnxAudioPlatformShutdown(void)
{
    /* Called once when the app leaves, never at a scene boundary. */
    ndspExit();
#ifndef TMNX_NDSP_TEST
    if (dev) { SDL_CloseAudioDevice(dev); dev = 0; }
    if (own_audio) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    own_audio = false;
#endif
}
void tmnxAudioSnapshot(TmnxAudioStats *out) { audio_lock(); *out = stats; audio_unlock(); }

/* Upstream uses these fixed mode settings only. */
void ndspSetOutputMode(int mode) { (void)mode; }
void ndspSetOutputCount(int count) { (void)count; }
void ndspChnSetFormat(int ch, int format) { (void)ch; (void)format; }

void ndspSetMasterVol(float vol) { audio_lock(); master = fixed_gain(vol); audio_unlock(); }
static bool good(int ch) { return (unsigned)ch < CHANNELS; }
void ndspChnReset(int ch) { if (good(ch)) { audio_lock(); reset_voice(&voice[ch]); audio_unlock(); } }
void ndspChnSetInterp(int ch, int mode)
{
    if (good(ch)) { audio_lock(); voice[ch].poly = mode == NDSP_INTERP_POLYPHASE; audio_unlock(); }
}
void ndspChnSetRate(int ch, float hz)
{
    if (!good(ch) || !(hz > 0.f && hz <= OUT_HZ * 8.f)) return;
    uint32_t step = (uint32_t)((double)hz * ONE / OUT_HZ + 0.5);
    if (!step) step = 1;
    audio_lock();
    voice[ch].step = step;
    voice[ch].filter = hz <= OUT_HZ ? 0 : hz <= OUT_HZ * 1.23f ? 1 : hz <= OUT_HZ * 1.64f ? 2 : 3;
    audio_unlock();
}
void ndspChnSetAdpcmCoefs(int ch, const uint16_t *coefs)
{
    if (good(ch)) { audio_lock(); memcpy(voice[ch].coefs, coefs, sizeof(voice[ch].coefs)); audio_unlock(); }
}
void ndspChnSetMix(int ch, const float *mix)
{
    if (good(ch)) {
        audio_lock();
        voice[ch].mix_l = fixed_gain(mix[0]);
        voice[ch].mix_r = fixed_gain(mix[1]);
        audio_unlock();
    }
}
void ndspChnSetPaused(int ch, bool pause)
{
    if (good(ch)) { audio_lock(); voice[ch].paused = pause; audio_unlock(); }
}
bool ndspChnIsPlaying(int ch)
{
    if (!good(ch)) return false;
    audio_lock();
    bool playing = available(&voice[ch]) || (ch < 2 && music_pending[ch].owner);
    audio_unlock();
    return playing;
}
void ndspChnWaveBufClear(int ch)
{
    if (good(ch)) { audio_lock(); clear_queue(&voice[ch]); audio_unlock(); }
}
static void queue_buffer(Buffer *b, ndspWaveBuf *wave)
{
    b->owner = wave;
    b->bytes = wave->data_adpcm;
    b->samples = wave->nsamples;
    b->set_state = wave->adpcm_data != NULL;
    if (b->set_state) b->state = *wave->adpcm_data;
    b->loop = wave->looping;
    atomic_store_explicit(&wave->status, NDSP_WBUF_QUEUED, memory_order_release);
}

/* A stereo effect owns two fresh SFX voices. Publish both under the
 * same lock: a callback must not consume the first side on its own. */
bool tmnxAudioQueueSfxPair(int l, ndspWaveBuf *left, int r, ndspWaveBuf *right)
{
    if (!good(l) || !good(r) || l < 2 || r < 2 || l == r ||
        !left || !right || left == right ||
        !left->data_adpcm || !right->data_adpcm || !left->nsamples ||
        left->nsamples != right->nsamples || left->looping != right->looping)
        return false;
    audio_lock();
    Voice *a = &voice[l], *b = &voice[r];
    if (!logical_live || available(a) || available(b)) {
        ++stats.rejected_buffers;
        audio_unlock();
        return false;
    }
    queue_buffer(&a->queue[a->read], left);
    queue_buffer(&b->queue[b->read], right);
    a->count = b->count = 1;
    audio_unlock();
    return true;
}

void ndspChnWaveBufAdd(int ch, ndspWaveBuf *wave)
{
    if (!wave) return;
    if (!good(ch) || !wave->data_adpcm || !wave->nsamples) {
        atomic_store_explicit(&wave->status, NDSP_WBUF_DONE, memory_order_release);
        return;
    }
    audio_lock();
    if (!logical_live) {
        atomic_store_explicit(&wave->status, NDSP_WBUF_DONE, memory_order_release);
        audio_unlock();
        return;
    }
    Voice *v = &voice[ch];
    for (int i = 0; i < v->count; ++i) {
        if (v->queue[(v->read + i) % QSIZE].owner == wave) {
            ++stats.rejected_buffers;
            audio_unlock();
            return;
        }
    }
    if (ch < 2 && music_pending[ch].owner == wave) {
        ++stats.rejected_buffers;
        audio_unlock();
        return;
    }
    if (v->count == QSIZE || (ch < 2 && music_pending[ch].owner)) {
        ++stats.rejected_buffers;
        atomic_store_explicit(&wave->status, NDSP_WBUF_DONE, memory_order_release);
        audio_unlock();
        return;
    }
    Buffer *b = ch < 2 ? &music_pending[ch] : &v->queue[(v->read + v->count++) % QSIZE];
    queue_buffer(b, wave);
    /* Main thread supplies the two sides separately; the callback consumes an
     * inseparable pair, including when it interrupts a block submission. */
    if (ch < 2 && music_pending[0].owner && music_pending[1].owner) {
        for (unsigned i = 0; i < 2; i++) {
            Voice *m = &voice[i];
            m->queue[(m->read + m->count++) % QSIZE] = music_pending[i];
            music_pending[i].owner = NULL;
        }
    }
    audio_unlock();
}
