/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "passive-roles-v2.h"
#include "passive-capture-budget.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

static unsigned probe(Tmn2Plan *p,Tmn2Point *x,int32_t dx)
{
    ++x->render;++x->loop_frame;x->view_x_q8+=dx;
    return tmn2_observe(p,x);
}

static void native_scope(void)
{
    Tmn2Plan p={.roles={{TMN2_ANY,TMN2_ANY,4,TMN2_SCROLL,TMN2_EXACT,0},
                        {79,TMN2_ANY,4,TMN2_BUSY,TMN2_EXACT,2},
                        {91,2,4,TMN2_BUSY,TMN2_PRIVATE_ONE_CODE,2},
                        {91,2,4,TMN2_BUSY,TMN2_PRIVATE_ONE_CODE,2}},.length=4};
    Tmn2Point x={.gate=TMN2_ANY,.wave=TMN2_ANY,.episode=4,.room=1,.may_scroll=true};
    assert(!probe(&p,&x,256)); /* menu cannot prime movement */
    x.gameplay=true;
    assert(!probe(&p,&x,0));assert(!probe(&p,&x,0));
    assert(!probe(&p,&x,11));assert(!probe(&p,&x,-11));
    assert(!probe(&p,&x,256));
    x.room=2;assert(!probe(&p,&x,256)); /* different real room */
    assert(!probe(&p,&x,4096)); /* camera snap */
    assert(!probe(&p,&x,256)); assert(!probe(&p,&x,-256)); /* direction change */
    x.may_scroll=false;assert(!probe(&p,&x,256)); /* shake, pause, fade, etc. */
    x.may_scroll=true;
    assert(!probe(&p,&x,256));assert(!probe(&p,&x,256));
    assert(probe(&p,&x,256)==1 && p.current_delta_q8==256 && p.motion_steps==2);
    assert(!probe(&p,&x,256)); /* exactly one selection */
    x.gated=true;x.gate=79;x.wave=TMN2_ANY;x.enemies=3;
    assert(!probe(&p,&x,0)); /* not a real wave yet */
    x.wave=1;x.enemies=1;assert(!probe(&p,&x,0));
    x.gate=80;x.enemies=2;assert(!probe(&p,&x,0));
    x.gate=79;assert(probe(&p,&x,0)==2);
    x.gate=91;assert(!probe(&p,&x,0));
    x.wave=2;x.episode=3;assert(!probe(&p,&x,0));
    x.episode=4;assert(probe(&p,&x,0)==3);assert(probe(&p,&x,0)==4);
    assert(!probe(&p,&x,0));
}

static void negative_controls(void)
{
    const Tmn2Role e={TMN2_ANY,TMN2_ANY,2,TMN2_SCROLL,TMN2_EXACT,0};
    Tmn2Plan p={.roles={e},.length=1};
    Tmn2Point x={.episode=2,.room=0,.gameplay=true,.may_scroll=true,
        .gate=TMN2_ANY,.wave=TMN2_ANY,.view_x_q8=INT_MIN};
    assert(!probe(&p,&x,0));x.view_x_q8=INT_MAX;assert(!probe(&p,&x,0));
    assert(!probe(&p,&x,-256));x.loop_frame+=3;assert(!probe(&p,&x,-256));
    assert(!probe(&p,&x,-256));x.render+=2;assert(!probe(&p,&x,-256));
    assert(!probe(&p,&x,-256));assert(tmn2_observe(&p,&x)==0 && p.blocked);
    p=(Tmn2Plan){.roles={e},.length=1};
    assert(!probe(&p,&x,-256));assert(!probe(&p,&x,-256));
    assert(probe(&p,&x,-256)==1 && p.current_delta_q8==-256);
    Tmn2Role unsafe=e;unsafe.policy=TMN2_PRIVATE_ONE_CODE;assert(!tmn2_role_valid(&unsafe));
    unsafe.kind=TMN2_BUSY;unsafe.minimum_enemies=2;unsafe.gate=9;assert(!tmn2_role_valid(&unsafe));
    unsafe.wave=4;assert(tmn2_role_valid(&unsafe));
    p=(Tmn2Plan){.roles={e,{.episode=1,.kind=TMN2_BUSY,.minimum_enemies=1}},.length=2};
    assert(!probe(&p,&x,-256) && p.blocked); /* malformed later clause cannot partially run */
    p=(Tmn2Plan){.roles={e},.length=1};x.gated=true;
    assert(!probe(&p,&x,0) && p.blocked); /* corrupt gated metadata */
}

static void arbiter(void)
{
    Tmn2SwapChannels s={0};Tmn2SwapIntent q;
    assert(tmn2_view_id("60\n",3,TMN2_MANUAL_LIMIT)==60);
    assert(!tmn2_view_id("61\n",3,TMN2_MANUAL_LIMIT));
    assert(tmn2_view_id("4\n",2,TMN2_PROOF_LIMIT)==4);
    assert(!tmn2_view_id("5\n",2,TMN2_PROOF_LIMIT));
    assert(!tmn2_view_id("01\n",3,TMN2_MANUAL_LIMIT));
    assert(!tmn2_view_id("1\r\n",3,TMN2_MANUAL_LIMIT));
    assert(tmn2_choose_view(s,2,0).lane==TMN2_BAD_VIEW);
    assert(tmn2_choose_view(s,0,2).lane==TMN2_BAD_VIEW);
    q=tmn2_choose_view(s,1,0);assert(q.lane==TMN2_MANUAL_VIEW && q.id==1 && !q.part);
    assert(tmn2_view_saved(&s,q) && !tmn2_view_saved(&s,q));
    assert(tmn2_choose_view(s,2,1).lane==TMN2_BAD_VIEW);
    q=tmn2_choose_view(s,1,1);assert(q.lane==TMN2_PROOF_VIEW && q.id==1 && !q.part);
    assert(tmn2_view_saved(&s,q));
    assert(tmn2_choose_view(s,1,0).lane==TMN2_BAD_VIEW);
    assert(tmn2_choose_view(s,1,2).lane==TMN2_BAD_VIEW);
    q=tmn2_choose_view(s,1,1);assert(q.lane==TMN2_PROOF_VIEW && q.part==1 && tmn2_view_saved(&s,q));
    q=tmn2_choose_view(s,1,1);assert(q.lane==TMN2_MANUAL_VIEW && q.part==1 && tmn2_view_saved(&s,q));
    assert(!tmn2_choose_view(s,1,1).lane);
    assert(tmn2_choose_view(s,2,1).lane==TMN2_MANUAL_VIEW);
    for(unsigned i=2;i<=60;i++)for(unsigned j=0;j<2;j++){
        q=tmn2_choose_view(s,i,1);assert(q.lane==TMN2_MANUAL_VIEW && q.id==i && q.part==j);
        assert(tmn2_view_saved(&s,q));
    }
    assert(tmn2_choose_view(s,1,1).lane==TMN2_BAD_VIEW);
    assert(tmn2_choose_view(s,61,1).lane==TMN2_BAD_VIEW);
    assert(tmn2_choose_view(s,60,2).lane==TMN2_PROOF_VIEW);
}

int main(void)
{
    native_scope();negative_controls();arbiter();
    puts("PASS: generic original-role eligibility and independent bounded display observations");
    return 0;
}
