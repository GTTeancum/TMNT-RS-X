/* SPDX-License-Identifier: GPL-2.0-or-later
 * Pure bounded arbitration for passive display observations. Manual requests
 * cannot substitute for native proof and never own the controller.
 */
#ifndef TMN2_PASSIVE_CAPTURE_BUDGET_H
#define TMN2_PASSIVE_CAPTURE_BUDGET_H
#include <stdbool.h>
#include <stddef.h>

enum { TMN2_NO_VIEW=0, TMN2_MANUAL_VIEW=1, TMN2_PROOF_VIEW=2, TMN2_BAD_VIEW=3 };
enum { TMN2_MANUAL_LIMIT=60, TMN2_PROOF_LIMIT=4, TMN2_SWAP_COUNT=2 };
typedef struct { unsigned id, samples; } Tmn2SwapProgress;
typedef struct { Tmn2SwapProgress manual, proof; } Tmn2SwapChannels;
typedef struct { unsigned lane, id, part; } Tmn2SwapIntent;

static inline unsigned tmn2_view_id(const char *p, size_t n, unsigned high)
{
    if (!p || (n!=2 && n!=3) || p[n-1]!='\n' || p[0]<'1' || p[0]>'9') return 0;
    unsigned i=(unsigned)(p[0]-'0');
    if (n==3) {
        if (p[1]<'0'||p[1]>'9') return 0;
        i=10*i+(unsigned)(p[1]-'0');
    }
    return i<=high?i:0;
}

static inline Tmn2SwapIntent tmn2_lane(Tmn2SwapProgress progress, unsigned lane,
                                       unsigned requested, unsigned high)
{
    if (progress.id>high || progress.samples>TMN2_SWAP_COUNT || requested>high ||
        (!progress.id && progress.samples) || (progress.id && !progress.samples))
        return (Tmn2SwapIntent){TMN2_BAD_VIEW,0,0};
    if (progress.id && progress.samples<TMN2_SWAP_COUNT) {
        if (progress.id!=requested) return (Tmn2SwapIntent){TMN2_BAD_VIEW,0,0};
        return (Tmn2SwapIntent){lane,requested,progress.samples};
    }
    if (!requested || requested==progress.id) return (Tmn2SwapIntent){0,0,0};
    if (requested!=progress.id+1) return (Tmn2SwapIntent){TMN2_BAD_VIEW,0,0};
    return (Tmn2SwapIntent){lane,requested,0};
}

/* A proof gets consecutive owned swaps even when a manual request was already
 * open. A manual pair can straddle a proof and is never a proof itself. Requests
 * within one namespace cannot be skipped, replaced mid-pair or replayed. */
static inline Tmn2SwapIntent tmn2_choose_view(Tmn2SwapChannels s,
                                              unsigned manual, unsigned proof)
{
    const Tmn2SwapIntent p=tmn2_lane(s.proof,TMN2_PROOF_VIEW,proof,TMN2_PROOF_LIMIT);
    const Tmn2SwapIntent m=tmn2_lane(s.manual,TMN2_MANUAL_VIEW,manual,TMN2_MANUAL_LIMIT);
    if (p.lane==TMN2_BAD_VIEW || m.lane==TMN2_BAD_VIEW) return (Tmn2SwapIntent){TMN2_BAD_VIEW,0,0};
    return p.lane?p:m;
}

/* Call only after real display swap AND successful exclusive file sealing.
 * Read failure, missed swap or an abandoned/open request gets no advancement. */
static inline bool tmn2_view_saved(Tmn2SwapChannels *s, Tmn2SwapIntent w)
{
    if (!s || (w.lane!=TMN2_MANUAL_VIEW && w.lane!=TMN2_PROOF_VIEW)) return false;
    Tmn2SwapProgress *p=w.lane==TMN2_PROOF_VIEW?&s->proof:&s->manual;
    const unsigned max=w.lane==TMN2_PROOF_VIEW?TMN2_PROOF_LIMIT:TMN2_MANUAL_LIMIT;
    const Tmn2SwapIntent want=tmn2_lane(*p,w.lane,w.id,max);
    if (want.lane!=w.lane || want.part!=w.part) return false;
    p->id=w.id;p->samples=w.part+1;
    return true;
}
#endif
