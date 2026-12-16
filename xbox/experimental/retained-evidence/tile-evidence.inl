/* Never part of an ordinary or timed title. */
#ifndef TMNX_PRIVATE_TILE_EVIDENCE
#error explicitly distinguish untimed tile evidence
#endif
#include "tap.h"
#ifdef TMNX_TILE_EXTERNAL_HOLD
#include <windows.h>
#endif
extern bool tmnxTileCaptureRequest(unsigned role,unsigned frames);
extern bool tmnxTileCaptureLatest(unsigned *stamp,unsigned *role,unsigned *part,unsigned *renderFrame);
static const TmnTapRule plan[]={
/*ROLE_LIST*/
};
static TmnTileTap tap;
static bool initialized,incomplete;

static bool tmnxTapStart(void){
    if(incomplete)return false;
    if(!initialized){
        if(!tmnTapInit(&tap,plan,sizeof plan/sizeof plan[0]))return !(incomplete=true);
        initialized=true;
    }
    return true;
}
static void tmnxTapObservedCommit(unsigned present,bool gpu){
    if(!tmnxTapStart())return;
    TmnTapStamp s;
    if(tmnxTileCaptureLatest(&s.stamp,&s.role,&s.part,&s.renderFrame))
        tmnTapPresent(&tap,present,gpu,&s);
}
static void tmnxTapObservedScene(TmnTapScene s){
    if(!tmnxTapStart())return;
    TmnTapFrame o;
    unsigned arm;
    enum TmnTapType t=tmnTapScene(&tap,s,tmnxTileCaptureRequest,&arm,&o);
    if(t==TMN_TAP_FAULT){
        DbgPrint("TMNXTAP|v1|fault|present=%u|frame=%u\n",s.present,s.frame);
        incomplete=true;return;
    }
    if(arm)DbgPrint("TMNXTAP|v1|armed|role=%u|stage=%u|gate=%d|wave=%d|frame=%u|present=%u\n",
                    arm,s.stage,s.gate,s.wave,s.frame,s.present);
    if(t==TMN_TAP_FRAME||t==TMN_TAP_LAST){
        unsigned aperture=0;
#ifdef TMNX_TILE_EXTERNAL_HOLD
        aperture=t==TMN_TAP_LAST?1200u:0u;
#endif
        DbgPrint("TMNXTAP|v1|observed|role=%u|part=%u|stamp=%u|render=%u|stage=%u|gate=%d|wave=%d|frame=%u|present=%u|gpu=%u|live=%u|enemies=%u|hp=%d|cam=%d|hold_ms=%u\n",
            o.capture.role,o.capture.part,o.capture.stamp,o.capture.renderFrame,s.stage,s.gate,s.wave,
            s.frame,s.present,o.gpu,s.live,s.enemies,s.hp,s.camera,aperture);
#ifdef TMNX_TILE_EXTERNAL_HOLD
        if(aperture){
            Sleep(aperture);
            DbgPrint("TMNXTAP|v1|end|role=%u|part=%u|stamp=%u|present=%u\n",
                     o.capture.role,o.capture.part,o.capture.stamp,s.present);
        }
#endif
    }
}
