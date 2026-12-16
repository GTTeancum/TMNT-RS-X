/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_LOCAL_PARTY_H
#define TMNX_LOCAL_PARTY_H
#include "tmnx-pad-state.h"
#include <string.h>

typedef struct {
	char animProject[24];
	int palette;
	unsigned seat;
} TmnxLocalMember;

/* Authored cast IDs are a contiguous P1-P4 roster. The controls bound to
 * them are stable seats, which need not be contiguous. Nothing compacts or
 * renumbers the roster after the session starts. */
typedef struct {
	unsigned count;
	TmnxLocalMember member[TMNX_LOCAL_SEATS];
} TmnxLocalParty;

static inline bool tmnxPartyAppend(TmnxLocalParty* party, unsigned seat, const char* animProject, int palette)
{
	if (!animProject || !animProject[0] || strlen(animProject) >= sizeof(party->member[0].animProject) ||
	    seat >= TMNX_LOCAL_SEATS || party->count >= TMNX_LOCAL_SEATS)
		return false;
	for (unsigned i = 0; i < party->count; i++)
		if (party->member[i].seat == seat || !strcmp(party->member[i].animProject, animProject))
			return false;
	TmnxLocalMember* p = &party->member[party->count++];
	strcpy(p->animProject, animProject);
	p->palette = palette;
	p->seat = seat;
	return true;
}
#endif
