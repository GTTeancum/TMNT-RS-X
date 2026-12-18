#include "solo_combat_ring.h"

#include <float.h>
#include <limits.h>
#include <math.h>

static bool actor_ok(unsigned actor) { return actor>=1 && actor<=MARVEL_RING_OPENING_BUGS; }
static unsigned actor_bit(unsigned actor) { return 1u<<(actor-1); }
static bool finite_point(MarvelRingPoint v) { return isfinite(v.x)&&isfinite(v.y)&&isfinite(v.z); }

static const unsigned layers[MARVEL_RING_SLOTS]={1,1,2,2,4,4,1,1,1,1};
static const int x_direction[MARVEL_RING_SLOTS]={-1,1,-1,1,-1,1,-1,-1,1,1};
static const int wait_y_direction[4]={-1,1,-1,1};

bool marvel_ring_init(MarvelSoloCombatRing *s,const MarvelRingConfig *cfg,float *timers,size_t n)
{
    unsigned i;
    if (!s || !cfg || !timers || !n || cfg->tokens<=0 || cfg->max_attack_occupants<=0 ||
        cfg->max_attack_occupants>6 || cfg->tokens>6 || cfg->starting_max_hp<=0 ||
        cfg->starting_max_hp>INT_MAX/3 || !isfinite(cfg->reachable_height) ||
        !isfinite(cfg->close_offset)||!isfinite(cfg->medium_offset)||!isfinite(cfg->far_offset) ||
        !isfinite(cfg->wait_x)||!isfinite(cfg->wait_y)||!isfinite(cfg->base_token_cooldown) ||
        !isfinite(cfg->high_hp_extra)||!isfinite(cfg->low_hp_extra)||
        !isfinite(cfg->max_hp_extra)||!isfinite(cfg->med_hp_extra))
        return false;
    *s=(MarvelSoloCombatRing){0};
    s->cfg=*cfg;s->cooldowns=timers;s->cooldown_capacity=n;
    for (i=0;i<MARVEL_RING_OPENING_BUGS;i++) s->foe[i].slot=-1;
    for (i=0;i<MARVEL_RING_SLOTS;i++) s->slots[i].action=1;
    return true;
}

int marvel_ring_attack_slot(unsigned layer,bool right)
{
    return layer==1 ? (right?1:0) : layer==2 ? (right?3:2) : layer==4 ? (right?5:4) : -1;
}

bool marvel_ring_destination(const MarvelSoloCombatRing *s,const MarvelRingSample *sample,
                             unsigned requester,unsigned slot,MarvelRingPoint *p)
{
    const float offsets[3]={s?s->cfg.close_offset:0,s?s->cfg.medium_offset:0,s?s->cfg.far_offset:0};
    float offset,near,far,lo,hi,vx;
    int dir;
    if (!s || !sample || !p || !actor_ok(requester) || slot>=MARVEL_RING_SLOTS ||
        !(sample->known_foes_mask&actor_bit(requester)) ||
        !finite_point(sample->foe[requester-1]) || !finite_point(sample->owner_ground) ||
        !isfinite(sample->owner_vulnerability_reach_x) ||
        !isfinite(sample->min_reach_x)||!isfinite(sample->max_reach_x))
        return false;
    *p=sample->owner_ground;
    dir=x_direction[slot];
    if (slot>=6) {
        p->x+=s->cfg.wait_x*(float)dir;
        p->y+=s->cfg.wait_y*(float)wait_y_direction[slot-6];
        return finite_point(*p);
    }
    offset=offsets[slot/2];
    near=p->x+((sample->owner_vulnerability_reach_x+sample->min_reach_x)+offset)*(float)dir;
    far=p->x+(sample->owner_vulnerability_reach_x+fmaxf(sample->max_reach_x,offset))*(float)dir;
    lo=dir<0?far:near; hi=dir<0?near:far;
    vx=sample->foe[requester-1].x;
    /* Reversed stock limits collapse to original lower argument:
     * ParisMath.Clamp loads arg1 twice before setting both limits. */
    if (hi<lo) hi=lo;
    p->x=fminf(fmaxf(vx,lo),hi);
    return finite_point(*p);
}

static bool inside(MarvelRingRect r,MarvelRingPoint p)
{
    const float x=truncf(p.x), y=truncf(p.y-p.z);
    return x>=r.x && (double)x<(int64_t)r.x+r.w &&
           y>=r.y && (double)y<(int64_t)r.y+r.h;
}

bool marvel_ring_opening_height(void *opaque,unsigned requester,MarvelRingPoint p,
                                MarvelRingTile *out)
{
    const MarvelRingStageHeight *g=opaque;
    MarvelRingTile sample;
    MarvelRingRect r;
    int x[5],y[5];
    unsigned i;
    if (!g || !g->read_height || !out || !finite_point(p)) return false;
    if (!requester) return g->read_height(g->context,p.x,p.y,out);
    if (!actor_ok(requester)) return false;
    r=g->actual_bug_collision_box;
    /* Only the bounded source case is accepted. Inflate(-1,-1) before sampling. */
    if (r.x!=-16 || r.y!=-8 || r.w!=32 || r.h!=16) return false;
    r.x++;r.y++;r.w-=2;r.h-=2;
    x[0]=r.x+r.w/2; y[0]=r.y+r.h/2;
    x[1]=r.x;         y[1]=r.y;
    x[2]=r.x+r.w-1;   y[2]=r.y;
    x[3]=r.x;         y[3]=r.y+r.h-1;
    x[4]=r.x+r.w-1;   y[4]=r.y+r.h-1;
    for (i=0;i<5;i++) {
        if (!g->read_height(g->context,p.x+x[i],p.y+y[i],&sample) || !isfinite(sample.height))
            return false;
        if (!i || sample.height>out->height) *out=sample;
    }
    return true;
}

static bool slot_blocked(const MarvelSoloCombatRing *s,const MarvelRingSample *p,unsigned requester,
                         MarvelRingPoint dst,bool *blocked)
{
    MarvelRingTile candidate,owner;
    *blocked=true;
    if (!inside(s->bounds,dst) || !p->scene_available) return true;
    if (!p->floor || !p->floor(p->floor_context,requester,dst,&candidate) ||
        !isfinite(candidate.height))
        return false;
    if (!(candidate.flags&(p->scene_allows_pits?768u:256u))) return true;
    if (!finite_point(p->owner_position) || !p->floor(p->floor_context,0,p->owner_position,&owner) ||
        !isfinite(owner.height))
        return false;
    *blocked=fabsf(candidate.height-fmaxf(0.0f,owner.height))>s->cfg.reachable_height;
    return true;
}

static float distance2(MarvelRingPoint a,MarvelRingPoint b)
{
    const float x=a.x-b.x,y=a.y-b.y;
    return x*x+y*y;
}

bool marvel_ring_has_token(const MarvelSoloCombatRing *s,unsigned id)
{
    return s && actor_ok(id) && (s->token_holders&actor_bit(id));
}

static unsigned token_count(unsigned value)
{
    unsigned n=0;
    for (;value;value>>=1) n+=value&1u;
    return n;
}

bool marvel_ring_request_token(MarvelSoloCombatRing *s,unsigned id,bool attackable,bool ignore)
{
    size_t used;
    if (!s || !actor_ok(id) || !attackable) return false;
    if (marvel_ring_has_token(s,id)) return true;
    used=token_count(s->token_holders);
    if (!ignore) used+=s->cooldown_count;
    if (used >= (size_t)s->cfg.tokens) return false;
    s->token_holders|=actor_bit(id);
    return true;
}

bool marvel_ring_release_token(MarvelSoloCombatRing *s,unsigned id,bool cooldown,int hp,float ratio)
{
    float extra;
    if (!s || !actor_ok(id) || (cooldown&&(!isfinite(ratio) || s->cooldown_count>=s->cooldown_capacity)))
        return false;
    s->token_holders&=~actor_bit(id);
    if (!cooldown) return true;
    if (ratio>=(float)s->cfg.starting_max_hp) extra=s->cfg.max_hp_extra;
    else if (hp>=s->cfg.starting_max_hp*3/4) extra=s->cfg.high_hp_extra;
    else if (hp>=s->cfg.starting_max_hp/2) extra=s->cfg.med_hp_extra;
    else extra=s->cfg.low_hp_extra;
    s->cooldowns[s->cooldown_count++]=s->cfg.base_token_cooldown+extra;
    return true;
}

bool marvel_ring_owner_tick(MarvelSoloCombatRing *s,float dt,bool camera,MarvelRingRect r)
{
    size_t n=0,i;
    if (!s || !isfinite(dt)||dt<0 || (camera&&(r.w<32||r.h<8||r.x>INT_MAX-16||r.y>INT_MAX-4)))
        return false;
    for (i=0;i<s->cooldown_count;i++) {
        const float left=s->cooldowns[i]-dt;
        if (left>0.0f) s->cooldowns[n++]=left;
    }
    s->cooldown_count=n;
    if (camera) s->bounds=(MarvelRingRect){r.x+16,r.y+4,r.w-32,r.h-8};
    return true;
}

bool marvel_ring_attack_slot_available(const MarvelSoloCombatRing *s)
{
    int count=0;
    if (!s) return false;
    /* Count the action value, even if the slot is Wait or has no occupant.
     * ReleaseCurrentSlot does not reset this field. */
    for(unsigned i=0;i<MARVEL_RING_SLOTS;i++) count+=s->slots[i].action==2;
    return count<s->cfg.max_attack_occupants;
}

bool marvel_ring_is_full(const MarvelSoloCombatRing *s)
{
    if (!s) return false;
    for(unsigned i=0;i<MARVEL_RING_SLOTS;i++) if (!s->slots[i].occupant) return false;
    return true;
}

bool marvel_ring_release_slot(MarvelSoloCombatRing *s,unsigned id)
{
    MarvelRingFoeRef *a;
    if (!s || !actor_ok(id)) return false;
    a=&s->foe[id-1];
    if (a->slot>=0) {
        s->slots[a->slot].occupant=0; /* Retail does not recheck Occupant==this old reference. */
        a->slot=-1;
    }
    return true;
}

static void acquire(MarvelSoloCombatRing *s,unsigned actor,unsigned slot)
{
    MarvelRingFoeRef *a=&s->foe[actor-1];
    const bool seeking=a->slot>=0 && s->slots[a->slot].action==2;
    (void)marvel_ring_release_slot(s,actor);
    s->slots[slot].occupant=actor;
    a->slot=(int)slot;
    s->slots[slot].action=seeking?2u:1u;
    a->deferred_release=false;
}

MarvelRingResult marvel_ring_select(MarvelSoloCombatRing *s,const MarvelRingSample *p,
                                   unsigned requester,unsigned types,unsigned mask,int side)
{
    unsigned best_priority=0, i;
    float best_distance=FLT_MAX;
    int best=-1;
    if (!s || !p || !actor_ok(requester) || !(p->known_foes_mask&actor_bit(requester)) ||
        !finite_point(p->foe[requester-1]) || side<-1 || side>1 || (types&~5u) || (mask&~7u))
        return MARVEL_RING_UNSUPPORTED;
    for(i=0;i<MARVEL_RING_SLOTS;i++) {
        const unsigned prio=i<6?0:2;
        const unsigned typ=i<6?1:4;
        unsigned occupant;
        float d;
        bool blocked;
        MarvelRingPoint dst;
        if (side && i<6 && x_direction[i]!=side) continue;
        if (!marvel_ring_destination(s,p,requester,i,&dst) || !slot_blocked(s,p,requester,dst,&blocked))
            return MARVEL_RING_UNSUPPORTED;
        if (blocked || (types&typ)!=typ) continue;
        occupant=s->slots[i].occupant;
        d=distance2(p->foe[requester-1],dst);
        if (!occupant || occupant==requester) {
            if (best>=0 && (prio>best_priority || (prio==best_priority && !(d<best_distance))))
                continue;
        } else {
            float held_d;
            if (!actor_ok(occupant) || !(p->known_foes_mask&actor_bit(occupant)) ||
                !finite_point(p->foe[occupant-1]))
                return MARVEL_RING_UNSUPPORTED;
            held_d=(float)sqrt((double)distance2(p->foe[occupant-1],dst));
            if (marvel_ring_has_token(s,occupant) || (best>=0 && prio>best_priority) ||
                !(sqrt((double)d)<(double)(held_d-20.0f)) || !(d<best_distance))
                continue;
        }
        if ((mask&layers[i])!=layers[i]) continue;
        best=(int)i;best_priority=prio;best_distance=d;
    }
    if (best<0) {
        (void)marvel_ring_release_slot(s,requester);
        return MARVEL_RING_NO_SLOT;
    }
    /* The winning occupied branch in the owned release image stores null in
     * its displaced-actor local just as the free branch does. AcquireSlot
     * overwrites the claimant but leaves that other actor's pointer alone. */
    acquire(s,requester,(unsigned)best);
    return MARVEL_RING_ASSIGNED;
}

MarvelRingResult marvel_ring_poll(MarvelSoloCombatRing *s,const MarvelRingSample *p,
                                 unsigned requester,float dt,bool authority,bool can_acquire,
                                 bool target,unsigned mask,int side,int hp,float ratio)
{
    MarvelRingFoeRef *a;
    if (!s || !actor_ok(requester) || !isfinite(dt) || dt<0)
        return MARVEL_RING_UNSUPPORTED;
    if (!authority || !can_acquire || !target) return MARVEL_RING_UNCHANGED_NO_POLL;
    a=&s->foe[requester-1];
    a->poll_remaining-=dt;
    if (a->poll_remaining>0.0f) return MARVEL_RING_UNCHANGED_NO_POLL;
    a->poll_remaining=1.0f;
    if (a->slot>=0 && mask && !(mask&layers[a->slot]) &&
        !marvel_ring_release_if_held_and_slot(s,requester,hp,ratio))
        return MARVEL_RING_UNSUPPORTED;
    return marvel_ring_select(s,p,requester,5,mask,side);
}

bool marvel_ring_release_if_held_and_slot(MarvelSoloCombatRing *s,unsigned id,int hp,float ratio)
{
    if (!s || !actor_ok(id)) return false;
    if (marvel_ring_has_token(s,id) && !marvel_ring_release_token(s,id,true,hp,ratio))
        return false;
    return marvel_ring_release_slot(s,id);
}

void marvel_ring_mark_deferred_release(MarvelSoloCombatRing *s,unsigned id)
{
    if (s && actor_ok(id)) s->foe[id-1].deferred_release=true;
}

bool marvel_ring_foe_tick_prelude(MarvelSoloCombatRing *s,unsigned id,int hp,float ratio)
{
    MarvelRingFoeRef *a;
    if (!s || !actor_ok(id)) return false;
    a=&s->foe[id-1];
    if (!a->deferred_release) return true;
    if (a->slot>=0 && !marvel_ring_release_if_held_and_slot(s,id,hp,ratio)) return false;
    a->deferred_release=false;
    return true;
}

bool marvel_ring_set_slot_action(MarvelSoloCombatRing *s,unsigned id,unsigned action)
{
    if (!s || !actor_ok(id) || (action!=1 && action!=2) || s->foe[id-1].slot<0)
        return false;
    s->slots[s->foe[id-1].slot].action=action;
    return true;
}
