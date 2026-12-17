/* SPDX-License-Identifier: GPL-3.0-or-later
 * A host request generation is not an address or a guest IRQ epoch.
 * Use only with a real observed device write and actual compose binding. */
#ifndef TMNX_PHASE_GENERATION_H
#define TMNX_PHASE_GENERATION_H
#include "phase-device.h"
#define TP_GENERATION_BUSY UINT64_C(0x8000000000000000)
enum { TP_SOURCE_UNKNOWN=0, TP_SOURCE_GL=1, TP_SOURCE_VGA=2 };

static inline uint64_t tp_generation(uint32_t epoch,uint32_t owner){
    return epoch && epoch<=TP_HOST_MAX && tp_page(owner)?((uint64_t)epoch<<32)|owner:0;
}
static inline uint64_t tp_selected(uint64_t before,uint64_t after,uint32_t actual){
    return before && before==after && !(before&TP_GENERATION_BUSY) &&
        (uint32_t)before==actual && tp_page(actual)?before:0;
}
static inline bool tp_swap(TpDeviceLane*l,uint64_t ns,uint64_t key,unsigned source){
    if(!source || source>TP_SOURCE_VGA || !key || key!=tp_generation((uint32_t)(key>>32),(uint32_t)key)){
        key=0;source=TP_SOURCE_UNKNOWN;
    }
    return tp_device(l,ns,(uint32_t)(key>>32)|(source<<30),(uint32_t)key);
}
#endif
