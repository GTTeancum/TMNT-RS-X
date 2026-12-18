#include "next_camera_wave.h"
#include <math.h>

static const struct NextMembers {
    uint8_t count;
    enum MarvelNextRole ids[MARVEL_NEXT_MAX_MEMBERS];
    float delay_s;
    uint8_t threshold;
} expected[MARVEL_NEXT_SOLO_ROWS]={
    {1,{MARVEL_NEXT_EAT},1.5f,0},
    {2,{MARVEL_NEXT_RUN_RIGHT_100,MARVEL_NEXT_ENV},0,0},
    {1,{MARVEL_NEXT_RUN_LEFT_140},1.5f,0},
    {1,{MARVEL_NEXT_RUN_LEFT_100},0,1},
    {1,{MARVEL_NEXT_RUN_RIGHT_140},.5f,0},
    {1,{MARVEL_NEXT_RUN_RIGHT_80},0,1}
};

static uint8_t row_mask(const MarvelNextRowConfig *r)
{
    uint8_t bits=0;
    for (unsigned i=0;i<r->count;++i)
        bits|=MARVEL_NEXT_BIT(r->ordered_members[i]);
    return bits;
}

static unsigned pop_count(uint8_t m)
{
    unsigned n=0;
    for (;m;m=(uint8_t)(m&(m-1u))) ++n;
    return n;
}

bool marvel_next_wave_init(MarvelNextCameraWave *s,const MarvelNextRowConfig *table,size_t n)
{
    if (!s) return false;
    *s=(MarvelNextCameraWave){0};
    s->row=-1;
    if (!table || n!=MARVEL_NEXT_SOLO_ROWS) return false;
    for (size_t i=0;i<n;++i) {
        const MarvelNextRowConfig *r=&table[i];
        if (r->count!=expected[i].count || r->starts_active!=(i==0) ||
            r->delay_s!=expected[i].delay_s || r->threshold!=expected[i].threshold)
            return false;
        for (unsigned j=0;j<r->count;++j)
            if (r->ordered_members[j]!=expected[i].ids[j]) return false;
    }
    for (size_t i=0;i<n;++i) s->rows[i]=table[i];
    s->phase=MARVEL_NEXT_DORMANT;
    return true;
}

static uint8_t active_blockers(uint8_t members,const MarvelNextReports *reports)
{
    uint8_t bits=0;
    for (unsigned i=0;i<MARVEL_NEXT_ROLE_COUNT;++i) {
        uint8_t b=MARVEL_NEXT_BIT(i);
        if ((members&b) && reports->actors[i].resolved && reports->actors[i].active &&
            (i==MARVEL_NEXT_ENV ? !reports->env_controller_finished :
                                  reports->actors[i].enemy_blocks))
            bits|=b;
    }
    return bits;
}

static bool all_resolved(const MarvelNextReports *r)
{
    if (!r) return false;
    for (unsigned i=0;i<MARVEL_NEXT_ROLE_COUNT;++i)
        if (!r->actors[i].resolved) return false;
    return true;
}

uint8_t marvel_next_wave_blockers(const MarvelNextCameraWave *s,const MarvelNextReports *r)
{
    if (!s || !r || s->phase==MARVEL_NEXT_UNINITIALIZED) return 0;
    /* All authored members here have no inactive blocker source. Garbage_002
     * is a Breakable, not a valid AnimatedEnemySpawner link. */
    return active_blockers(s->leases,r);
}

static void enter_row(MarvelNextCameraWave *s,int index,const MarvelNextReports *reports,
                      MarvelNextAdmission *out)
{
    const MarvelNextRowConfig *r=&s->rows[index];
    s->row=index;
    s->force_delay=false;
    s->phase=MARVEL_NEXT_ADMITTING;
    s->admitted_count=0; /* actual membership grows as ordered dispatch runs */
    out->events|=MARVEL_NEXT_ENTER_ROW;
    out->row=index;
    out->member_count=r->count;
    for (unsigned i=0;i<r->count;++i) {
        enum MarvelNextRole id=r->ordered_members[i];
        uint8_t b=MARVEL_NEXT_BIT(id);
        out->members[i]=id;
        if (!r->starts_active && !reports->actors[id].start_active) {
            out->reset_member|=b; /* Reset also applies to inactive CutscenePlayer. */
            out->activate|=b;
            out->post_reset|=b;
        }
    }
}

bool marvel_next_wave_tick(MarvelNextCameraWave *s,float dt,MarvelNextCameraGate gate,
                          const MarvelNextReports *r,MarvelNextAdmission *out)
{
    if (!s || !all_resolved(r) || !out || !isfinite(dt) || dt<0 ||
        (s->phase!=MARVEL_NEXT_DORMANT && s->phase!=MARVEL_NEXT_RUNNING && s->phase!=MARVEL_NEXT_DONE))
        return false;
    if (s->phase==MARVEL_NEXT_RUNNING && (s->row<0 || s->row>=MARVEL_NEXT_SOLO_ROWS))
        return false;
    *out=(MarvelNextAdmission){.row=s->row};
    if (s->phase==MARVEL_NEXT_DONE) return true;
    const bool eligible=gate.block_authority && gate.owning_camera_matches;
    if (s->phase==MARVEL_NEXT_DORMANT) {
        if (eligible && gate.allowed_to_activate) enter_row(s,0,r,out);
        return true;
    }
    s->remaining_s-=dt;
    const uint8_t blockers=marvel_next_wave_blockers(s,r);
    out->previous_blockers=blockers;
    if (!eligible) return true;
    const MarvelNextRowConfig *row=&s->rows[s->row];
    const bool last=s->row==MARVEL_NEXT_SOLO_ROWS-1;
    const bool threshold=pop_count(blockers)<=(last?0u:row->threshold) && !s->force_delay;
    const bool timeout=row->delay_s>0 && s->remaining_s<=0;
    if (!threshold && !timeout) return true;
    out->events=(uint8_t)((threshold?MARVEL_NEXT_THRESHOLD_READY:0) |
                         (timeout?MARVEL_NEXT_TIMEOUT_READY:0));
    out->retired_leases=(uint8_t)(s->leases & ~blockers);
    s->leases=blockers; /* membership only: do not deactivate existing actors */
    if (last) {
        s->row=MARVEL_NEXT_AUTHORED_ROWS;
        s->force_delay=false;
        s->phase=MARVEL_NEXT_DONE;
        out->row=s->row;
        out->events|=MARVEL_NEXT_BLOCK_DONE;
    } else {
        enter_row(s,s->row+1,r,out);
    }
    return true;
}

bool marvel_next_wave_admit_member(MarvelNextCameraWave *s, enum MarvelNextRole role)
{
    if (!s || s->phase != MARVEL_NEXT_ADMITTING ||
        s->row < 0 || s->row >= MARVEL_NEXT_SOLO_ROWS ||
        (unsigned)role >= MARVEL_NEXT_ROLE_COUNT)
        return false;
    const MarvelNextRowConfig *r = &s->rows[s->row];
    if (s->admitted_count >= r->count || r->ordered_members[s->admitted_count] != role)
        return false;
    ++s->admitted_count;
    s->leases |= MARVEL_NEXT_BIT(role);
    return true;
}

bool marvel_next_wave_settle(MarvelNextCameraWave *s,const MarvelNextReports *r)
{
    if (!s || !all_resolved(r) || s->phase!=MARVEL_NEXT_ADMITTING ||
        s->row<0 || s->row>=MARVEL_NEXT_SOLO_ROWS) return false;
    const MarvelNextRowConfig *row=&s->rows[s->row];
    if (s->admitted_count != row->count) return false;
    if (row->delay_s>0) {
        s->force_delay=active_blockers(row_mask(row),r)==0;
        s->remaining_s=row->delay_s;
    }
    s->phase=MARVEL_NEXT_RUNNING;
    return true;
}

bool marvel_next_wave_garbage_predeath(MarvelNextCameraWave *s,bool auth,MarvelNextPropEvent *out)
{
    if (!s || !out || s->phase==MARVEL_NEXT_UNINITIALIZED || !auth || s->garbage_sent)
        return false;
    s->garbage_sent=true;
    *out=(MarvelNextPropEvent){MARVEL_NEXT_EAT,11,0};
    return true;
}
