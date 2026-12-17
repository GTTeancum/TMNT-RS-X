/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host-side diagnostic metadata only. Separate one-writer lanes so the
 * vCPU and PGRAPH thread do not acquire any new mutex on the hot path.
 * Begin/end/snapshot synchronize with the existing observer outside this
 * helper. Do not read a lane while its producer is running. */
#ifndef TMNX_GPU_PHASE_DEVICE_H
#define TMNX_GPU_PHASE_DEVICE_H
#include "phase-clock.h"

enum { TP_HOST_MAX=2048, TP_HOST_HEAD_BYTES=16, TP_HOST_ROW_BYTES=16 };
typedef struct { uint64_t ns; uint32_t a,b; } TpDeviceEvent;
typedef struct {
    TpDeviceEvent events[TP_HOST_MAX];
    uint32_t count;
    bool bad;
} TpDeviceLane;
typedef struct { TpDeviceLane put,terminal; } TpDevice;
static inline bool tp_device(TpDeviceLane *l,uint64_t ns,uint32_t a,uint32_t b){
    if(!l||l->bad)return false;
    if(!ns||l->count>=TP_HOST_MAX||(l->count&&ns<l->events[l->count-1u].ns)){
        l->bad=true;return false;
    }
    l->events[l->count++]=(TpDeviceEvent){ns,a,b};
    return true;
}
static inline bool tp_device_encode(const TpDevice*d,const char tag[8],TpWrite put,void*ctx){
    if(!d||!put||d->put.bad||d->terminal.bad||d->put.count>TP_HOST_MAX||d->terminal.count>TP_HOST_MAX)return false;
    uint8_t b[TP_HOST_HEAD_BYTES];
    for(unsigned i=0;i<8u;i++)b[i]=(uint8_t)tag[i];
    tp_le32(b+8,d->put.count);tp_le32(b+12,d->terminal.count);
    if(!put(ctx,b,sizeof b))return false;
    for(unsigned k=0;k<2u;k++){
        const TpDeviceLane *l=k?&d->terminal:&d->put;
        for(unsigned i=0;i<l->count;i++){
            const TpDeviceEvent *e=l->events+i;
            tp_le64(b,e->ns);tp_le32(b+8,e->a);tp_le32(b+12,e->b);
            if(!put(ctx,b,sizeof b))return false;
        }
    }
    return true;
}
static inline bool tp_device_output(const TpDevice*d,TpWrite put,void*ctx){
    return tp_device_encode(d,"TMNDEV1",put,ctx);
}
#endif
