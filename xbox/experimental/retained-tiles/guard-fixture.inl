/* SPDX-License-Identifier: GPL-3.0-or-later. Synthetic transport negative/positive. */
void tmnxAudioServiceDuringDraw(void){} /* Offline test: no audio subsystem. */
static void makeWord(uint8_t *p,unsigned off,unsigned v){
    for(unsigned i=0;i<4;i++)p[off+i]=(uint8_t)(v>>(i*8u));
}
static int syntheticCapture(void){
    const char *fault=getenv("TMN_CAPTURE_FAULT");
    if(fault){
        if(!strcmp(fault,"unknown"))testUnknown=1;
        else if(!strcmp(fault,"disk"))testFree=TC_DISK_RESERVE+2u*TC_FILE_CAP-1;
        else if(!strcmp(fault,"write"))testShort=1;
        else if(!strcmp(fault,"close"))testClose=1;
        else if(!strcmp(fault,"exists")){}
        else return 15;
    }
    bool fractional=getenv("TMN_CAPTURE_SUBPIX")!=NULL;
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
    unsigned seq,role,part,frame;
    if(tmnxTileCaptureLatest(&seq,&role,&part,&frame)||
       tmnxTileCaptureRequest(0,2)||tmnxTileCaptureRequest(1,0)||
       tmnxTileCaptureRequest(1,5)||!tmnxTileCaptureRequest(1,2)||
       tmnxTileCaptureRequest(2,2))return 7;
    for(unsigned k=0;k<2;k++){
        if(!C3D_FrameBegin(0))return 8;
        C2D_TargetClear(top,0x68334422u);
        for(unsigned j=0;j<256;j++)palette[j]=(j&1?0xff000000u:0u)|(j*0x00010305u&0x00ffffffu);
        palKey=(const uint8_t*)palette;
        d.left+=k;
        if(fractional){
            d.left=-8.375f+(float)k*0.03125f;d.top=0.4375f;
            d.w=327.15625f;d.h=213.65625f;d.flipX=true;d.flipY=(k&1u)!=0;
            d.uv.left=5.0f/512.0f;d.uv.right=491.0f/512.0f;
            d.uv.top=249.0f/256.0f;d.uv.bottom=15.0f/256.0f;
        }
        paint(&d);
        if(fractional){
            Draw rot=d;rot.left=133.3125f;rot.top=83.84375f;
            rot.w=149.583f;rot.h=117.28125f;rot.angle=0.27634f;
            rot.cx=64.6875f;rot.cy=73.3125f;rot.z+=0.125f;rot.flipY=true;
            paint(&rot);
        }
        __real_C3D_FrameEnd(0);
        bool got=tmnxTileCaptureLatest(&seq,&role,&part,&frame);
        if(fault&&got)return 11;
        if(!fault&&(!got||seq!=k+1||role!=1||part!=k+1||frame!=k+1))return 12;
    }
    if(tmnxTileCaptureRequest(1,1))return 13;
    C3D_RenderTargetDelete(top);
    return 0;
}
