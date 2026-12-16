#include <assert.h>
#include "tap.h"

static unsigned armRole, armParts;
static bool armGranted=true;

static bool arm(unsigned role,unsigned count){
    armRole=role;armParts=count;return armGranted;
}

static enum TmnTapType observe(TmnTileTap*t,unsigned f,int camera,int gate,
              int wave,unsigned enemies,bool live,unsigned ordinal,unsigned *mark,TmnTapFrame*out){
    return tmnTapScene(t,(TmnTapScene){.frame=f,.present=ordinal,.stage=1,.enemies=enemies,
        .gate=gate,.wave=wave,.hp=1,.camera=camera,.live=live},arm,mark,out);
}

static void commit(TmnTileTap*t,unsigned ordinal,unsigned stamp,unsigned role,
    unsigned part,unsigned render,bool gpu){
    TmnTapStamp s={stamp,role,part,render};
    tmnTapPresent(t,ordinal,gpu,&s);
}

int main(void){
    const TmnTapRule r[2]={{.role=1,.count=2,.stage=1,.minEnemies=2,.maxEnemies=5,.stable=2,
                       .gate=5,.wave=2},{.role=2,.count=1,.stage=1,.maxEnemies=0,.stable=2,
                       .gate=-1,.wave=-2,.minimumCameraStep=2,.afterRoles=1u<<1}};
    TmnTileTap t;TmnTapFrame out;
    unsigned mark=0;
    assert(tmnTapInit(&t,r,2));
    assert(observe(&t,1,50,5,2,2,true,9,&mark,&out)==TMN_TAP_IDLE&&!mark);
    assert(observe(&t,2,50,5,2,2,true,10,&mark,&out)==TMN_TAP_IDLE&&mark==1);
    assert(armRole==1&&armParts==2);
    commit(&t,11,1,1,1,500,false);
    commit(&t,11,1,1,1,500,false); /* duplicate non-new stamp */
    assert(observe(&t,3,50,5,2,3,true,11,&mark,&out)==TMN_TAP_FRAME);
    assert(out.capture.renderFrame==500&&out.scene.frame==3&&out.scene.present==11&&!out.gpu);
    commit(&t,12,2,1,2,501,true);
    assert(observe(&t,4,50,5,2,3,true,12,&mark,&out)==TMN_TAP_LAST&&out.gpu);
    assert(observe(&t,5,55,-1,-1,0,true,13,&mark,&out)==TMN_TAP_IDLE&&!mark);
    assert(observe(&t,6,60,-1,-1,0,true,14,&mark,&out)==TMN_TAP_IDLE&&!mark);
    assert(observe(&t,7,65,-1,-1,0,true,15,&mark,&out)==TMN_TAP_IDLE&&mark==2);
    commit(&t,16,3,2,1,5000,false);
    assert(observe(&t,8,70,-1,-1,0,true,16,&mark,&out)==TMN_TAP_LAST&&out.capture.part==1);
    assert(tmnTapInit(&t,r,1));
    assert(observe(&t,1,50,5,2,2,true,9,&mark,&out)==TMN_TAP_IDLE&&!mark);
    assert(observe(&t,2,50,5,2,2,true,10,&mark,&out)==TMN_TAP_IDLE&&mark);
    commit(&t,11,1,1,1,1,true);
    assert(observe(&t,3,52,6,2,3,true,11,&mark,&out)==TMN_TAP_FAULT); /* gate changed */
    assert(tmnTapInit(&t,r,1));
    assert(observe(&t,1,50,5,2,2,true,9,&mark,&out)==TMN_TAP_IDLE&&!mark);
    assert(observe(&t,2,50,5,2,2,true,10,&mark,&out)==TMN_TAP_IDLE&&mark);
    commit(&t,11,2,1,1,1,true);
    assert(observe(&t,3,50,5,2,3,true,11,&mark,&out)==TMN_TAP_FAULT); /* missed exact part */
    assert(tmnTapInit(&t,r,1));
    assert(observe(&t,1,50,5,2,2,true,9,&mark,&out)==TMN_TAP_IDLE&&!mark);
    assert(observe(&t,2,50,5,2,2,true,10,&mark,&out)==TMN_TAP_IDLE&&mark);
    commit(&t,999,1,1,1,1,true);
    assert(observe(&t,3,50,5,2,3,true,11,&mark,&out)==TMN_TAP_FAULT); /* owner-cut mismatch */
    assert(tmnTapInit(&t,r,1));
    assert(observe(&t,1,50,5,2,2,true,9,&mark,&out)==TMN_TAP_IDLE&&!mark);
    armGranted=false;
    assert(observe(&t,2,50,5,2,2,true,10,&mark,&out)==TMN_TAP_FAULT);
    return 0;
}
