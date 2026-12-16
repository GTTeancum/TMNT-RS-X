/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_PAD_STATE_H
#define TMNX_PAD_STATE_H

#include <stdbool.h>
#include <stdint.h>

enum { TMNX_LOCAL_SEATS = 4 };

typedef struct {
	uint32_t held, down;
	int16_t dx, dy;
	bool attached;
} TmnxPadSample;

typedef struct {
	TmnxPadSample input;
	int32_t instance;
	unsigned port; /* 1..4 for a verified Xbox root port, 0 if unknown */
	bool assigned, waitNeutral;
} TmnxPadSeat;

typedef struct { TmnxPadSeat seat[TMNX_LOCAL_SEATS]; } TmnxPadBank;

/* An SDL device index may move on insert/remove. A live instance never
 * moves, and an occupied Xbox root port keeps its seat across reconnects. */
static inline int tmnxPadSeatFor(const TmnxPadBank* bank, int32_t instance, unsigned port)
{
	int fresh = -1, reserved = -1;
	if (instance < 0 || port > TMNX_LOCAL_SEATS)
		return -1;
	for (int i = 0; i < TMNX_LOCAL_SEATS; ++i) {
		const TmnxPadSeat* s = &bank->seat[i];
		if (s->input.attached && s->instance == instance)
			return -1;
		if (port && s->assigned && s->port == port) {
			if (s->input.attached)
				return -1;
			reserved = i;
		}
		if (!s->assigned && fresh < 0)
			fresh = i;
	}
	return reserved >= 0 ? reserved : fresh;
}

static inline void tmnxPadAttach(TmnxPadBank* bank, unsigned i, int32_t instance, unsigned port)
{
	TmnxPadSeat* s = &bank->seat[i];
	/* Preserve first-boot P1 edges. A replug at any seat, or an initial
	 * attachment at P2-4, cannot submit an action from held controls. */
	s->waitNeutral = s->assigned || i != 0;
	s->assigned = true;
	s->instance = instance;
	s->port = port;
	s->input = (TmnxPadSample){ .attached = true };
}

static inline void tmnxPadDetach(TmnxPadBank* bank, unsigned i)
{
	bank->seat[i].input = (TmnxPadSample){ 0 };
}

static inline void tmnxPadUpdate(TmnxPadBank* bank, unsigned i, uint32_t held, int dx, int dy)
{
	TmnxPadSeat* s = &bank->seat[i];
	if (!s->input.attached)
		return;
	if (s->waitNeutral) {
		if (!held && dx >= -46 && dx <= 46 && dy >= -46 && dy <= 46)
			s->waitNeutral = false;
		return;
	}
	s->input = (TmnxPadSample){ held, held & ~s->input.held, (int16_t)dx, (int16_t)dy, true };
}

/* Start a new prompt only outside a match. Unknown host-device identities
 * are not safe to reassign to an active player's slot. */
static inline void tmnxPadForgetDetachedHostSeats(TmnxPadBank* bank)
{
	for (unsigned i = 0; i < TMNX_LOCAL_SEATS; ++i)
		if (bank->seat[i].assigned && !bank->seat[i].port && !bank->seat[i].input.attached)
			bank->seat[i] = (TmnxPadSeat){ 0 };
}

static inline TmnxPadSample tmnxPadAfterPause(TmnxPadSample pad, uint32_t* suppress)
{
	*suppress &= pad.held; /* a release permanently ends that button's gate */
	pad.held &= ~*suppress;
	pad.down &= ~*suppress;
	return pad;
}

/* Implemented by the platform. Scan once; every seat reads the same frame. */
TmnxPadSample tmnxPadRead(unsigned seat);
void tmnxPadLobbyOpen(void);

#endif
