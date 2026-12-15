// SPDX-License-Identifier: GPL-3.0-or-later
/* Host-only exercise of the actual SDL_atomic.c operations using SDL's own API
 * types. Supply the host spin primitive required by SDL's fallback. This test
 * does not replace any executable code in the Xbox port. */
#include "SDL_internal.h"
#include "SDL_atomic.h"
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static void check(int ok, int line) {
    if (!ok) {
        fprintf(stderr, "Unexpected atomic result at line %d\n", line);
        exit(2);
    }
}
#define CHECK(expr) check((expr), __LINE__)

void SDL_AtomicLock(SDL_SpinLock *lock) {
    while (__atomic_exchange_n(lock, 1, __ATOMIC_ACQUIRE))
        sched_yield();
}
void SDL_AtomicUnlock(SDL_SpinLock *lock) {
    __atomic_store_n(lock, 0, __ATOMIC_RELEASE);
}

enum { THREADS = 8, ITERATIONS = 50000, MESSAGES = 12000, STRIPES = 64 };
static SDL_atomic_t counts[STRIPES], total, sequence, acknowledgement;
static int payload;

static void *increment(void *token) {
    uintptr_t index = (uintptr_t)token;
    for (int i = 0; i < ITERATIONS; ++i) {
        SDL_AtomicAdd(&total, 1);
        SDL_AtomicAdd(&counts[(i + index * 3) % STRIPES], 1);
    }
    return NULL;
}

static void *receive(void *unused) {
    (void)unused;
    for (int i = 1; i <= MESSAGES; ++i) {
        while (SDL_AtomicGet(&sequence) != i) sched_yield();
        SDL_MemoryBarrierAcquireFunction();
        CHECK(payload == i * 7);
        SDL_AtomicSet(&acknowledgement, i);
    }
    return NULL;
}

int main(void) {
    SDL_atomic_t a = { 0 };
    int v[3];
    void *p = NULL;
    CHECK(SDL_AtomicGet(&a) == 0);
    CHECK(SDL_AtomicSet(&a, -7) == 0);
    CHECK(!SDL_AtomicCAS(&a, 99, 88));
    CHECK(SDL_AtomicGet(&a) == -7);
    CHECK(SDL_AtomicCAS(&a, -7, 3));
    CHECK(SDL_AtomicAdd(&a, 11) == 3 && SDL_AtomicGet(&a) == 14);
    CHECK(SDL_AtomicSetPtr(&p, &v[0]) == NULL);
    CHECK(!SDL_AtomicCASPtr(&p, &v[2], &v[1]));
    CHECK(SDL_AtomicGetPtr(&p) == &v[0]);
    CHECK(SDL_AtomicCASPtr(&p, &v[0], &v[1]));
    CHECK(SDL_AtomicSetPtr(&p, NULL) == &v[1] && SDL_AtomicGetPtr(&p) == NULL);

    pthread_t workers[THREADS];
    for (uintptr_t i = 0; i < THREADS; ++i)
        CHECK(!pthread_create(&workers[i], NULL, increment, (void *)i));
    for (int i = 0; i < THREADS; ++i) CHECK(!pthread_join(workers[i], NULL));
    int sum = 0;
    for (int i = 0; i < STRIPES; ++i) sum += SDL_AtomicGet(&counts[i]);
    CHECK(sum == THREADS * ITERATIONS && SDL_AtomicGet(&total) == sum);

    CHECK(!pthread_create(&workers[0], NULL, receive, NULL));
    for (int i = 1; i <= MESSAGES; ++i) {
        while (SDL_AtomicGet(&acknowledgement) != i - 1) sched_yield();
        payload = i * 7;
        SDL_MemoryBarrierReleaseFunction();
        SDL_AtomicSet(&sequence, i);
    }
    CHECK(!pthread_join(workers[0], NULL));
    printf("PASS: integer/pointer operations, %d contended updates, %d ordered publications (host).\n",
           sum, MESSAGES);
    return 0;
}
