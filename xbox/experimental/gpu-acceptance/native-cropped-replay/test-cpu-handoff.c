/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cpu-handoff.h"
#include <assert.h>
#include <stdio.h>
enum { A=0x200000,B=0x400000,C=0x800000 };
static ProofCpuHandoff newlySelected(void){
    ProofCpuHandoff h={0};
    assert(proofCpuBegin(&h,A,B,A,true));
    assert(!proofCpuRelease(&h,A));
    assert(proofCpuSelect(&h,B));
    assert(!proofCpuRelease(&h,B)); /* PCRTC switched but active field unknown. */
    return h;
}
int main(void){
    ProofCpuHandoff h=newlySelected();
    assert(proofCpuEdge(&h,B,true)&&!proofCpuRelease(&h,B));
    assert(proofCpuEdge(&h,B,true)&&!proofCpuRelease(&h,B)); /* still aperture-pinned */
    assert(proofCpuEnd(&h,B,true)&&proofCpuRelease(&h,B)&&!proofCpuRelease(&h,A));
    h=newlySelected();assert(!proofCpuEnd(&h,B,true)&&!proofCpuRelease(&h,B));
    h=newlySelected();assert(!proofCpuEdge(&h,B,false)&&!proofCpuRelease(&h,B)); /* timed out */
    h=newlySelected();assert(proofCpuEdge(&h,B,true)&&!proofCpuEdge(&h,B,false)&&!proofCpuRelease(&h,B));
    h=newlySelected();assert(!proofCpuEdge(&h,A,true)&&!proofCpuRelease(&h,B)); /* stale scanout */
    h=newlySelected();assert(proofCpuEdge(&h,B,true)&&!proofCpuEdge(&h,C,true)&&!proofCpuRelease(&h,B));
    h=(ProofCpuHandoff){0};assert(!proofCpuBegin(&h,B,B,B,true)&&!proofCpuRelease(&h,B));
    h=(ProofCpuHandoff){0};assert(!proofCpuBegin(&h,A,B,C,true)&&!proofCpuRelease(&h,B));
    h=(ProofCpuHandoff){0};assert(!proofCpuBegin(&h,A,B,A,false)&&!proofCpuRelease(&h,B));
    h=(ProofCpuHandoff){0};assert(proofCpuBegin(&h,A,B,A,true)&&!proofCpuSelect(&h,A)&&!proofCpuRelease(&h,B));
    h=newlySelected();assert(proofCpuEdge(&h,B,true)&&proofCpuEdge(&h,B,true)&&!proofCpuEnd(&h,B,false));
    puts("CPU handback: old page pinned through two later genuine events and aperture; early, stale, changed and missing edges quarantined");
}
