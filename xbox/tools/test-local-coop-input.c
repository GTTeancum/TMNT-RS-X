/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include "tmnx-local-party.h"

int main(void)
{
	TmnxPadBank bank = {0};
	const int32_t id[4] = {401, 215, 781, 399};
	const unsigned port[4] = {1, 2, 3, 4};
	const char* name[4] = {"Leonardo", "Donatello", "Michelangelo", "Raphael"};
	TmnxLocalParty party = {0};
	for (unsigned i = 0; i < 4; ++i) {
		assert(tmnxPadSeatFor(&bank, id[i], port[i]) == (int)i);
		tmnxPadAttach(&bank, i, id[i], port[i]);
		assert(tmnxPadSeatFor(&bank, id[i], port[i]) == -1); /* repeat SDL add */
		tmnxPadUpdate(&bank, i, 1u << i, 10*(int)i, 0);
		assert(bank.seat[i].input.down == (i ? 0 : 1)); /* P1 legacy initial edge */
		tmnxPadUpdate(&bank, i, 0, 0, 0);
		assert(tmnxPartyAppend(&party, i, name[i], 1));
	}
	for (unsigned i = 0; i < 4; ++i) {
		tmnxPadUpdate(&bank, i, 1u << (i+4), 50*(int)i, -9*(int)i);
		assert(bank.seat[i].input.held == 1u << (i+4));
		assert(bank.seat[i].input.down == 1u << (i+4));
		assert(bank.seat[i].input.dx == 50*(int)i);
	}
	tmnxPadDetach(&bank, 1); /* P2 unplugs while P3/P4 keep distinct actions. */
	assert(!bank.seat[1].input.attached && !bank.seat[1].input.held && !bank.seat[1].input.down);
	assert(bank.seat[2].input.held == 64 && bank.seat[3].input.held == 128);
	assert(tmnxPadSeatFor(&bank, id[3], 4) == -1);
	assert(tmnxPadSeatFor(&bank, 1200, 2) == 1);
	tmnxPadAttach(&bank, 1, 1200, 2);
	tmnxPadUpdate(&bank, 1, 4096, -156, 12);
	assert(!bank.seat[1].input.held && !bank.seat[1].input.down && !bank.seat[1].input.dx);
	tmnxPadUpdate(&bank, 2, 64, 94, -3);
	tmnxPadUpdate(&bank, 3, 256, 0, 155);
	assert(bank.seat[2].input.down == 0 && bank.seat[3].input.down == 256);
	tmnxPadUpdate(&bank, 1, 0, 0, 0);
	tmnxPadUpdate(&bank, 1, 1024, 0, -135);
	assert(bank.seat[1].input.down == 1024 && bank.seat[1].input.dy == -135);
	for (unsigned i = 0; i < 4; ++i)
		assert(party.member[i].seat == i && !strcmp(party.member[i].animProject, name[i]));
	assert(party.count == 4);
	/* Controller state changes while gameplay is paused. P2's attack and
	 * P4's held action stay gated until an actual release in each seat. */
	uint32_t gate2 = bank.seat[1].input.held, gate4 = bank.seat[3].input.held;
	assert(!tmnxPadAfterPause(bank.seat[1].input, &gate2).held);
	assert(!tmnxPadAfterPause(bank.seat[3].input, &gate4).down);
	tmnxPadUpdate(&bank, 1, 0, 0, 0);
	assert(!tmnxPadAfterPause(bank.seat[1].input, &gate2).held && gate2 == 0);
	tmnxPadUpdate(&bank, 1, 1024, 0, 0);
	assert(tmnxPadAfterPause(bank.seat[1].input, &gate2).down == 1024);
	assert(!tmnxPadAfterPause(bank.seat[3].input, &gate4).held && gate4 == 256);
	assert(party.member[1].seat == 1 && party.member[3].seat == 3);

	TmnxLocalParty sparse = {0};
	assert(tmnxPartyAppend(&sparse, 0, name[0], 1));
	assert(!tmnxPartyAppend(&sparse, 2, name[0], 1));
	assert(!tmnxPartyAppend(&sparse, 0, name[2], 1));
	assert(tmnxPartyAppend(&sparse, 2, name[2], 1));
	assert(sparse.count == 2 && sparse.member[1].seat == 2);
	TmnxPadBank solo = {0}; /* matches old 'first controller', even if on port 4 */
	assert(tmnxPadSeatFor(&solo, 88, 4) == 0);
	tmnxPadAttach(&solo, 0, 88, 4);
	tmnxPadUpdate(&solo, 0, 1, 156, -156);
	assert(solo.seat[0].input.held == 1 && solo.seat[0].input.down == 1);
	assert(solo.seat[0].input.dx == 156 && solo.seat[0].input.dy == -156);
	puts("4 independent inputs; P2 unplug/rejoin, P3/P4 stable; paused-button release; sparse party; legacy P1");
}
