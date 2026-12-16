/* SPDX-License-Identifier: GPL-3.0-or-later
 * Pure fixed-capacity, memory-only observation helper. No time, input, or I/O.
 * Caller takes the authoritative QPC samples and emits ledger data AFTER a window. */
#ifndef TMNX_PASSIVE_COMMIT_METER_H
#define TMNX_PASSIVE_COMMIT_METER_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
enum {TMNX_MAX_METER_ROWS=8192, TMNX_NORMAL=0,
      TMNX_TIMED_EXCLUDED=1, TMNX_PROOF_EXCLUDED=2, TMNX_FLUSH_EXCLUDED=4};
typedef struct {
    uint64_t previous_qpc,commit_qpc,pace_first_qpc,pace_end_qpc;
    uint32_t successful_present, request_ordinal, requested_owner, simulation_tick;
    uint32_t original_draws,gpu_only,mixed,cpu_only,discarded,uploaded_bytes;
    uint32_t flags;
} TmnxPresentSample;
typedef struct {
    TmnxPresentSample *rows;
    size_t capacity,count;
    uint64_t last_qpc;
    uint32_t last_present,last_request,last_tick;
    bool open,failed;
} TmnxPassiveCommitMeter;
static inline bool tmnx_m_open(TmnxPassiveCommitMeter *m,TmnxPresentSample *rows,
    size_t cap,uint64_t qpc,uint32_t present)
{
    if(!m||!rows||!cap||cap>TMNX_MAX_METER_ROWS||!qpc||present==UINT32_MAX)return false;
    *m=(TmnxPassiveCommitMeter){.rows=rows,.capacity=cap,.last_qpc=qpc,.last_present=present,.open=true};
    return true;
}
static inline bool tmnx_m_observe(TmnxPassiveCommitMeter *m,const TmnxPresentSample *row)
{
    if(!m||!row||!m->open||m->failed)return false;
    uint64_t accounted=(uint64_t)row->gpu_only+row->mixed+row->cpu_only;
    const bool paced=row->pace_first_qpc||row->pace_end_qpc;
    const bool requested=row->request_ordinal!=0;
    if(m->count>=m->capacity||m->last_present==UINT32_MAX||
        row->successful_present!=m->last_present+1||row->previous_qpc!=m->last_qpc||
        row->commit_qpc<=m->last_qpc||row->simulation_tick<m->last_tick||
        accounted!=row->original_draws||row->original_draws>65536||
        (row->flags&~(TMNX_TIMED_EXCLUDED|TMNX_PROOF_EXCLUDED|TMNX_FLUSH_EXCLUDED))||
        (paced&&(row->pace_first_qpc<m->last_qpc||row->pace_end_qpc<=row->pace_first_qpc||
                 row->pace_end_qpc>row->commit_qpc||
                 row->pace_end_qpc-row->pace_first_qpc>=row->commit_qpc-m->last_qpc))||
        (requested&&(m->last_request==UINT32_MAX||row->request_ordinal!=m->last_request+1||
                   !row->requested_owner||(row->requested_owner&4095u)||
                   row->requested_owner>64u*1024u*1024u-640u*480u*4u))||
        (!requested&&(row->requested_owner||row->gpu_only||row->mixed))){
        m->failed=true;return false;
    }
    m->rows[m->count++]=*row;
    m->last_qpc=row->commit_qpc;m->last_present=row->successful_present;
    m->last_tick=row->simulation_tick;
    if(requested)m->last_request=row->request_ordinal;
    return true;
}
static inline bool tmnx_m_seal(TmnxPassiveCommitMeter *m)
{
    if(!m||!m->open)return false;
    m->open=false;
    return !m->failed&&m->count>1;
}
#endif

