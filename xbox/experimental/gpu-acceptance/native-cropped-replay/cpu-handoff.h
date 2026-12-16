/* SPDX-License-Identifier: GPL-3.0-or-later
 * Private proof scanout lifetime. Separate from DMA/PGRAPH retirement. */
#ifndef TMNX_PRIVATE_CPU_HANDOFF_H
#define TMNX_PRIVATE_CPU_HANDOFF_H
#include <stdint.h>
#include <stdbool.h>

enum ProofCpuPhase { CPU_HAND_IDLE, CPU_HAND_WRITING, CPU_HAND_POSTEDGE, CPU_HAND_OBSERVE, CPU_HAND_CLOSED, CPU_HAND_QUARANTINED };
typedef struct {
    enum ProofCpuPhase phase;
    uint32_t old, cpu;
    unsigned laterEdges;
} ProofCpuHandoff;
static inline bool proofCpuFail(ProofCpuHandoff *s){
    if(s)s->phase=CPU_HAND_QUARANTINED;
    return false;
}
static inline bool proofCpuBegin(ProofCpuHandoff *s,uint32_t outgoing,uint32_t cpu,
                                  uint32_t actual,bool gpuIdleAndOwned){
    if(!s||s->phase!=CPU_HAND_IDLE||!gpuIdleAndOwned||!outgoing||!cpu||outgoing==cpu||
       ((outgoing|cpu)&4095u)||actual!=outgoing)return proofCpuFail(s);
    *s=(ProofCpuHandoff){CPU_HAND_WRITING,outgoing,cpu,0};
    return true;
}
/* Raw PCRTC confirmation alone cannot retire the old display page. */
static inline bool proofCpuSelect(ProofCpuHandoff*s,uint32_t actual){
    if(!s||s->phase!=CPU_HAND_WRITING||actual!=s->cpu)return proofCpuFail(s);
    s->phase=CPU_HAND_POSTEDGE;return true;
}
/* The caller supplies success only from separately awaited *later* real
   IRQ events, never the edge used to issue the register write. Recheck
   physical ownership each time. Two distinct events cover field phase. */
static inline bool proofCpuEdge(ProofCpuHandoff*s,uint32_t actual,bool genuineLaterEdge){
    if(!s||s->phase!=CPU_HAND_POSTEDGE||actual!=s->cpu||!genuineLaterEdge)
        return proofCpuFail(s);
    if(++s->laterEdges==2)s->phase=CPU_HAND_OBSERVE;
    return true;
}
/* Optional external CPU composition aperture is bounded and independent
   of the timing cases. Retain pins through the complete aperture. */
static inline bool proofCpuEnd(ProofCpuHandoff*s,uint32_t actual,bool sameModeAndGeometry){
    if(!s||s->phase!=CPU_HAND_OBSERVE||s->laterEdges!=2||
       actual!=s->cpu||!sameModeAndGeometry)return proofCpuFail(s);
    s->phase=CPU_HAND_CLOSED;return true;
}
static inline bool proofCpuRelease(const ProofCpuHandoff*s,uint32_t actual){
    return s&&s->phase==CPU_HAND_CLOSED&&s->laterEdges==2&&actual==s->cpu;
}
#endif
