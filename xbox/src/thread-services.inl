/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Platform-owned SDL threads. Original source uses process-lifetime workers
 * waiting in LightEvent/LightSemaphore, plus ordinary joinable readers. A
 * detached handle cannot be joined or freed by its creator; the platform
 * retains the SDL lifetime so it can safely finish work at application exit.
 *
 * Lifecycle calls (init/create/join/free/stop) have one owner: the title's main
 * thread. Wait, release, signal and mutex APIs are safe from its workers.
 * C-only service callbacks may wait only after releasing resource locks, as
 * the checked upstream save/music/decode loops do. Shutdown may leave a
 * worker at an empty wait boundary, never during a callback's disk I/O.
 */
#include <setjmp.h>

#ifdef TMNX_XBOX
/* nxdk's bare PDCLib declaration omits this compiler-visible property. */
extern int setjmp(jmp_buf) __attribute__((returns_twice));
#endif

typedef struct TmnxThread {
    struct TmnxThread *next;
    SDL_Thread *sdl;
    SDL_sem *ready, *go, *done;
    void (*fn)(void *);
    void *arg;
    uintptr_t id;
    jmp_buf exit_at_idle;
    SDL_ThreadPriority prio;
    bool detached, tls_ok, canceled_before_start;
} TmnxThread;

typedef enum { TMNX_EVENT, TMNX_SEMAPHORE, TMNX_MUTEX } TmnxSyncKind;
typedef struct TmnxSync {
    struct TmnxSync *next;
    const void *owner; /* only compared, never dereferenced at shutdown */
    SDL_cond *condition;
    SDL_mutex *mutex;
    TmnxSyncKind kind;
    int count, maximum;
} TmnxSync;

static SDL_mutex *tmnx_core;
static SDL_TLSID tmnx_worker_tls;
static TmnxThread *tmnx_workers;
static TmnxSync *tmnx_sync_objects;
static uintptr_t tmnx_next_id;
static bool tmnx_stopping, tmnx_sync_failed;

#ifdef TMNX_THREAD_TEST
/* Fault injection only in the isolated test TU. No production behavior. */
static bool tmnx_test_fail_start, tmnx_test_fail_sync, tmnx_test_fail_tls;
#endif

static bool tmnxThreadsStart(void)
{
    if (tmnx_stopping) return false;
    if (tmnx_core) return true;
    tmnx_core = SDL_CreateMutex();
    tmnx_worker_tls = tmnx_core ? SDL_TLSCreate() : 0;
    if (tmnx_worker_tls) return true;
    if (tmnx_core) SDL_DestroyMutex(tmnx_core);
    tmnx_core = NULL;
    return false;
}

static TmnxThread *tmnxThreadFind(Thread handle)
{
    uintptr_t id = (uintptr_t)handle;
    for (TmnxThread *t = tmnx_workers; t; t = t->next)
        if (t->id == id) return t;
    return NULL;
}

static int SDLCALL tmnxThreadEntry(void *arg)
{
    TmnxThread *const t = arg;
#ifdef TMNX_THREAD_TEST
    t->tls_ok = !tmnx_test_fail_tls && SDL_TLSSet(tmnx_worker_tls, t, NULL) == 0;
#else
    t->tls_ok = SDL_TLSSet(tmnx_worker_tls, t, NULL) == 0;
#endif
    if (!t->tls_ok) {
        SDL_SemPost(t->ready);
    } else if (setjmp(t->exit_at_idle) == 0) {
        (void)SDL_SetThreadPriority(t->prio);
        SDL_SemPost(t->ready);
        if (SDL_SemWait(t->go) == 0 && !t->canceled_before_start) t->fn(t->arg);
    }
    (void)SDL_TLSSet(tmnx_worker_tls, NULL, NULL);
    SDL_SemPost(t->done);
    /* Return normally through SDL, including its TLS and native cleanup. */
    return 0;
}

static void tmnxThreadRelease(TmnxThread *t)
{
    if (t->sdl) SDL_WaitThread(t->sdl, NULL);
    if (t->ready) SDL_DestroySemaphore(t->ready);
    if (t->go) SDL_DestroySemaphore(t->go);
    if (t->done) SDL_DestroySemaphore(t->done);
    free(t);
}

static void tmnxRemoveThread(TmnxThread *target)
{
    /* Only the owner mutates the list. A running callback holds its own node
     * through SDL_WaitThread; obsolete public tokens are never dereferenced. */
    for (TmnxThread **t = &tmnx_workers; *t; t = &(*t)->next)
        if (*t == target) {
            *t = target->next;
            tmnxThreadRelease(target);
            return;
        }
}

static void tmnxReapFinishedDetached(void)
{
    TmnxThread **p = &tmnx_workers;
    while (*p) {
        TmnxThread *t = *p;
        if (!t->detached || SDL_SemTryWait(t->done) != 0) {
            p = &t->next;
            continue;
        }
        *p = t->next;
        tmnxThreadRelease(t);
    }
}

Thread threadCreate(void (*f)(void *), void *arg, size_t stack, int prio, int core, bool detached)
{
    (void)core; /* Original Xbox has a single CPU; no New-3DS core placement. */
    if (!f || !tmnx_core || tmnx_stopping || tmnx_next_id == UINTPTR_MAX) return NULL;
    tmnxReapFinishedDetached();
    if (tmnx_sync_failed) {
        tmnx_sync_failed = false;
        return NULL; /* Original worker callers already support synchronous fallback. */
    }
#ifdef TMNX_THREAD_TEST
    if (tmnx_test_fail_start) {
        tmnx_test_fail_start = false;
        return NULL;
    }
#endif
    TmnxThread *t = calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->ready = SDL_CreateSemaphore(0);
    t->go = SDL_CreateSemaphore(0);
    t->done = SDL_CreateSemaphore(0);
    if (!t->ready || !t->go || !t->done) { tmnxThreadRelease(t); return NULL; }
    t->fn = f;
    t->arg = arg;
    t->detached = detached;
    t->id = ++tmnx_next_id;
    t->prio = prio < 0x30 ? SDL_THREAD_PRIORITY_HIGH :
             prio > 0x30 ? SDL_THREAD_PRIORITY_LOW : SDL_THREAD_PRIORITY_NORMAL;
    /* The native SDL/PDCLib call chains need a little more stack than
     * libctru's 8/16 KiB. Respect larger caller requests. */
    const size_t floor = 64u * 1024u;
    if (stack && stack < floor) stack = floor;
    t->sdl = SDL_CreateThreadWithStackSize(tmnxThreadEntry, detached ? "tmnx-service" : "tmnx-reader", stack, t);
    if (!t->sdl) { tmnxThreadRelease(t); return NULL; }
    if (SDL_SemWait(t->ready) != 0 || !t->tls_ok) {
        t->canceled_before_start = true;
        SDL_SemPost(t->go);
        tmnxThreadRelease(t);
        return NULL;
    }
    t->next = tmnx_workers;
    tmnx_workers = t;
    SDL_SemPost(t->go);
    /* Token remains non-zero even after a detached function naturally exits.
     * Unlike a pointer, the monotonically assigned token cannot become a
     * different worker through address reuse. */
    return (Thread)t->id;
}

int threadJoin(Thread handle, u64 ns)
{
    TmnxThread *t = tmnxThreadFind(handle);
    if (!t || t->detached || SDL_TLSGet(tmnx_worker_tls) == t) return -1;
    int r;
    if (ns == UINT64_MAX) r = SDL_SemWait(t->done);
    else {
        u64 ms = ns / 1000000 + (ns % 1000000 != 0);
        if (ms >= UINT32_MAX) ms = UINT32_MAX - 1;
        r = ms ? SDL_SemWaitTimeout(t->done, (Uint32)ms) : SDL_SemTryWait(t->done);
    }
    if (r) return -1;
    SDL_SemPost(t->done); /* repeat joins and subsequent freeing stay valid */
    return 0;
}

void threadFree(Thread handle)
{
    TmnxThread *t = tmnxThreadFind(handle);
    if (!t || t->detached || SDL_TLSGet(tmnx_worker_tls) == t) return;
    tmnxRemoveThread(t);
}

static TmnxSync *tmnxInitSync(const void *owner, TmnxSyncKind kind, int count, int max)
{
    if (!tmnx_core || tmnx_stopping) return NULL;
    if (kind == TMNX_SEMAPHORE && (max < 1 || count < 0 || count > max)) {
        tmnx_sync_failed = true;
        return NULL;
    }
    SDL_LockMutex(tmnx_core);
    for (TmnxSync *s = tmnx_sync_objects; s; s = s->next)
        if (s->owner == owner && s->kind == kind) {
            /* Upstream re-initializes only when the old worker failed or
             * stopped. Preserve its actual mutex, reset event/counter. */
            s->count = count;
            s->maximum = max;
            SDL_UnlockMutex(tmnx_core);
            return s;
        }
#ifdef TMNX_THREAD_TEST
    if (tmnx_test_fail_sync) {
        tmnx_test_fail_sync = false;
        tmnx_sync_failed = true;
        SDL_UnlockMutex(tmnx_core);
        return NULL;
    }
#endif
    TmnxSync *s = calloc(1, sizeof(*s));
    if (s) {
        if (kind == TMNX_MUTEX) s->mutex = SDL_CreateMutex();
        else s->condition = SDL_CreateCond();
        if (s->condition || s->mutex) {
            s->kind = kind;
            s->owner = owner;
            s->count = count;
            s->maximum = max;
            s->next = tmnx_sync_objects;
            tmnx_sync_objects = s;
            SDL_UnlockMutex(tmnx_core);
            return s;
        }
        free(s);
    }
    tmnx_sync_failed = true;
    SDL_UnlockMutex(tmnx_core);
    return NULL;
}

void LightLock_Init(LightLock *p) { *p = tmnxInitSync(p, TMNX_MUTEX, 0, 0); }
void LightLock_Lock(LightLock *p) { TmnxSync *s = *p; if (s) SDL_LockMutex(s->mutex); }
void LightLock_Unlock(LightLock *p) { TmnxSync *s = *p; if (s) SDL_UnlockMutex(s->mutex); }

static void tmnxWait(TmnxSync *s, int count)
{
    if (!s || count < 1) return;
    SDL_LockMutex(tmnx_core);
    while (s->count < count) {
        if (tmnx_stopping) {
            TmnxThread *t = SDL_TLSGet(tmnx_worker_tls);
            SDL_UnlockMutex(tmnx_core);
            if (t) longjmp(t->exit_at_idle, 1);
            return;
        }
        SDL_CondWait(s->condition, tmnx_core);
    }
    /* Consume a real signal even when stopping. Wait again only when the
     * save has fully closed/replaced its file, or another worker is idle. */
    s->count -= count;
    SDL_UnlockMutex(tmnx_core);
}
static void tmnxSignal(TmnxSync *s, int n)
{
    if (!s || n < 1) return;
    SDL_LockMutex(tmnx_core);
    s->count += n > s->maximum - s->count ? s->maximum - s->count : n;
    SDL_CondBroadcast(s->condition);
    SDL_UnlockMutex(tmnx_core);
}
void LightSemaphore_Init(LightSemaphore *p, int n, int max)
{
    *p = tmnxInitSync(p, TMNX_SEMAPHORE, n, max);
}
void LightSemaphore_Acquire(LightSemaphore *p, int n) { tmnxWait(*p, n); }
void LightSemaphore_Release(LightSemaphore *p, int n) { tmnxSignal(*p, n); }
void LightEvent_Init(LightEvent *p, int type)
{
    (void)type; /* RESET_ONESHOT is the core's only event flavor. */
    *p = tmnxInitSync(p, TMNX_EVENT, 0, 1);
}
void LightEvent_Wait(LightEvent *p) { tmnxWait(*p, 1); }
void LightEvent_Signal(LightEvent *p) { tmnxSignal(*p, 1); }

static void tmnxThreadsStop(void)
{
    if (!tmnx_core) { tmnx_stopping = true; return; }
    SDL_LockMutex(tmnx_core);
    tmnx_stopping = true;
    for (TmnxSync *s = tmnx_sync_objects; s; s = s->next)
        if (s->condition) SDL_CondBroadcast(s->condition);
    SDL_UnlockMutex(tmnx_core);
    while (tmnx_workers) tmnxRemoveThread(tmnx_workers);
    /* No background write (and no held sync handle) survives SDL teardown. */
    while (tmnx_sync_objects) {
        TmnxSync *s = tmnx_sync_objects;
        tmnx_sync_objects = s->next;
        if (s->mutex) SDL_DestroyMutex(s->mutex);
        if (s->condition) SDL_DestroyCond(s->condition);
        free(s);
    }
    SDL_DestroyMutex(tmnx_core);
    tmnx_core = NULL;
}
