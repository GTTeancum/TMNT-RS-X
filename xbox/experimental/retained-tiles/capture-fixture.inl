/* SPDX-License-Identifier: GPL-3.0-or-later. Synthetic transport negative/positive. */
void tmnxAudioServiceDuringDraw(void){} /* Offline test: no audio subsystem. */
static void makeWord(uint8_t *p,unsigned off,unsigned v){
    for(unsigned i=0;i<4;i++)p[off+i]=(uint8_t)(v>>(i*8u));
}
static int syntheticCapture(void){
    enum { Inner=36+256+1024 };
    static uint8_t sample[Inner];
    memcpy(sample,"TD01",4);makeWord(sample,4,131072);makeWord(sample,8,256);
    makeWord(sample,12,0x00010009);makeWord(sample,16,2);makeWord(sample,20,36);
    makeWord(sample,24,292);makeWord(sample,28,Inner);
    for(unsigned i=0;i<256;i++)sample[36+i]=(uint8_t)(i&1u);
    for(unsigned i=0;i<1024;i++)sample[292+i]=(uint8_t)(i^(i>>1));
    if(!td_open(&fixtureMap,sample,sizeof sample,131072))return 5;
    fixtureOwned=sample;
    top=targetNew(400,240,400,240);if(!top)return 6;
    C3D_Tex t={.width=512,.height=256,.fmt=GPU_L8,.size=131072,.filter=GPU_NEAREST,.data=sample};
    Draw d={.texture=&t,.uv={.width=512,.height=256,.left=0,.right=1,.top=1,.bottom=0},
             .left=4,.top=11,.w=321,.h=213,.z=0.5f,.color=0xffffffffu};
    for(unsigned j=0;j<4;j++){d.tint.corners[j].color=0xffffffffu;d.tint.corners[j].blend=0;}
    C2D_Prepare();C2D_Init(1);C2D_SceneBegin(top);
    if(!tmnxTileCaptureRequest(1,2))return 7;
    for(unsigned k=0;k<2;k++){
        if(!C3D_FrameBegin(0))return 8;
        C2D_TargetClear(top,0x68334422u);
        for(unsigned j=0;j<256;j++)palette[j]=(j&1?0xff000000u:0u)|(j*0x00010305u&0x00ffffffu);
        palKey=(const uint8_t*)palette;
        d.left+=k;paint(&d);
        __real_C3D_FrameEnd(0);
    }
    C3D_RenderTargetDelete(top);
    return 0;
}
