/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include "tmnx-local-party.h"

/* Only the public SDK fields used by the resolver, with synthetic topology.
 * The actual Xbox compile type-checks that same adapter against pinned nxdk. */
typedef struct HUB_DEV_T HUB_DEV_T;
typedef struct { HUB_DEV_T* parent; unsigned port_num; } UDEV_T;
typedef struct { UDEV_T* udev; } IFACE_T;
struct HUB_DEV_T { IFACE_T* iface; unsigned bNbrPorts; };
typedef struct xid_dev_t {
	uint32_t uid;
	IFACE_T* iface;
	struct { unsigned bType; } xid_desc;
	struct xid_dev_t* next;
} xid_dev_t;
enum { XID_TYPE_GAMECONTROLLER = 1 };
#include "tmnx-xid-root.h"

static void testVerifiedRoot(void)
{
	const unsigned bus[4] = {3, 4, 1, 2};
	UDEV_T device[4] = {0};
	IFACE_T iface[4];
	xid_dev_t xid[4];
	for (unsigned i = 0; i < 4; i++) {
		device[i].port_num = bus[i];
		iface[i].udev = &device[i];
		/* Enumeration intentionally reversed, unlike the root labels. */
		xid[i] = (xid_dev_t){ 101u + i, &iface[i], {XID_TYPE_GAMECONTROLLER}, i ? &xid[i - 1] : NULL };
	}
	for (unsigned i = 0; i < 4; i++) assert(tmnxXidVerifiedRoot(&xid[3], 101 + i, false) == i + 1);
	assert(!tmnxXidVerifiedRoot(NULL, 102, false) && !tmnxXidVerifiedRoot(&xid[3], 990, false));
	xid[2].uid = 102;
	assert(!tmnxXidVerifiedRoot(&xid[3], 102, false)); /* both UIDs appear live */
	xid[2].uid = 103;
	device[2].port_num = bus[1];
	assert(!tmnxXidVerifiedRoot(&xid[3], 102, false)); /* distinct UIDs, same claimed port */
	device[2].port_num = bus[2];
	xid[1].xid_desc.bType = 3;
	assert(!tmnxXidVerifiedRoot(&xid[3], 102, false)); /* XID remote is not a gamepad */
	xid[1].xid_desc.bType = XID_TYPE_GAMECONTROLLER;
	xid[1].iface = NULL;
	assert(!tmnxXidVerifiedRoot(&xid[3], 102, false));
	xid[1].iface = &iface[1];
	iface[1].udev = NULL;
	assert(!tmnxXidVerifiedRoot(&xid[3], 102, false));
	iface[1].udev = &device[1];

	UDEV_T rootHub = { NULL, 1 };
	IFACE_T hubIf = { &rootHub };
	HUB_DEV_T internal = { &hubIf, 4 };
	for (unsigned i = 0; i < 4; i++) {
		device[i].parent = &internal;
		assert(tmnxXidVerifiedRoot(&xid[3], 101 + i, true) == i + 1);
		assert(!tmnxXidVerifiedRoot(&xid[3], 101 + i, false));
	}
	internal.bNbrPorts = 7;
	assert(!tmnxXidVerifiedRoot(&xid[3], 102, true));
	internal.bNbrPorts = 4;
	internal.iface = NULL;
	assert(!tmnxXidVerifiedRoot(&xid[3], 102, true));
	internal.iface = &hubIf;
	hubIf.udev = NULL;
	assert(!tmnxXidVerifiedRoot(&xid[3], 102, true));
	hubIf.udev = &rootHub;
	device[1].parent = NULL;
	assert(!tmnxXidVerifiedRoot(&xid[3], 102, true)); /* flagged board but missing stock parent */
	UDEV_T downstream = { &internal, 4 };
	IFACE_T downstreamIf = { &downstream };
	HUB_DEV_T external = { &downstreamIf, 4 };
	device[1].parent = &external;
	assert(!tmnxXidVerifiedRoot(&xid[3], 102, true)); /* includes an extra external hop */

	/* The second enumeration index could be 2 on this attachment, but the
	 * physical route is unknown. It cannot inherit detached hardware seat 2. */
	TmnxPadBank bank = {0};
	for (unsigned i = 0; i < 4; i++) tmnxPadAttach(&bank, i, (int32_t)i, i + 1);
	tmnxPadDetach(&bank, 1);
	const unsigned misleadingIndex = 2;
	const unsigned unknown = tmnxXidVerifiedRoot(&xid[3], 102, true);
	assert(misleadingIndex == bank.seat[1].port && !unknown);
	assert(tmnxPadSeatFor(&bank, 102, unknown) == -1);
	device[1].parent = &internal;
	device[1].port_num = 5;
	assert(!tmnxXidVerifiedRoot(&xid[3], 102, true));
	device[1].port_num = bus[1];
	assert(tmnxPadSeatFor(&bank, 102, tmnxXidVerifiedRoot(&xid[3], 102, true)) == 1);
	puts("XID root identity: direct and stock internal hub accepted; unknown enumeration, missing/duplicate UID and external paths rejected");
}

int main(void)
{
	testVerifiedRoot();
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
