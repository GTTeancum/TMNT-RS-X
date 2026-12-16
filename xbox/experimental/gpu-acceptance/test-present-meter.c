/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "present-meter.h"
#include <assert.h>
int main(void)
{
    TmnxPresentSample rows[3]={0};
    TmnxPassiveCommitMeter m;
    assert(tmnx_m_open(&m,rows,3,100,0));
    TmnxPresentSample x={.previous_qpc=100,.commit_qpc=129,.pace_first_qpc=120,
        .pace_end_qpc=128,.successful_present=1,.simulation_tick=1,
        .request_ordinal=1,.requested_owner=0x3300000,.original_draws=12,.gpu_only=12};
    assert(tmnx_m_observe(&m,&x));assert(rows[0].commit_qpc==129);
    TmnxPresentSample y={.previous_qpc=129,.commit_qpc=160,.successful_present=2,
        .simulation_tick=2,.original_draws=10,.cpu_only=10,.discarded=13};
    assert(tmnx_m_observe(&m,&y));assert(tmnx_m_seal(&m));
    assert(!tmnx_m_observe(&m,&y));
    assert(tmnx_m_open(&m,rows,1,100,0));assert(tmnx_m_observe(&m,&x));
    assert(!tmnx_m_observe(&m,&y)&&m.failed&&!tmnx_m_seal(&m));
    assert(tmnx_m_open(&m,rows,2,100,0)); x.pace_first_qpc=99;
    assert(!tmnx_m_observe(&m,&x)&&m.failed&&!tmnx_m_seal(&m));
    assert(tmnx_m_open(&m,rows,2,100,0)); x.pace_first_qpc=120;x.request_ordinal=0;
    assert(!tmnx_m_observe(&m,&x)&&m.failed&&!tmnx_m_seal(&m));
    return 0;
}

