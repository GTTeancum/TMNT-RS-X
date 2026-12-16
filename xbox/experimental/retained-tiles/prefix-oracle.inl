/* SPDX-License-Identifier: GPL-3.0-or-later
 * Temporal equivalence control only; I/O time is not a renderer claim. */
static bool transferPrefix(FILE *f,uint32_t *color,uint32_t *z,bool put){
    const unsigned width=ttmClip.x1-ttmClip.x0;
    for(int y=ttmClip.y0;y<ttmClip.y1;y++){
        const unsigned p=400u*y+ttmClip.x0;
        if(put){
            if(fwrite(color+p,4,width,f)!=width||fwrite(z+p,4,width,f)!=width)return false;
        }else if(fread(color+p,4,width,f)!=width||fread(z+p,4,width,f)!=width)return false;
    }
    return put||fgetc(f)==EOF;
}
static int prefixCommand(int argc,char **argv){
    (void)argc;
    bool save=!strcmp(argv[1],"--prefix");
    unsigned v[5];
    for(unsigned i=0;i<5;i++){
        char *end;unsigned long x=strtoul(argv[4+i],&end,10);
        if(*end||end==argv[4+i]||x>8192u)return 2;v[i]=(unsigned)x;
    }
    const unsigned x=v[0],y=v[1],w=v[2],h=v[3],cut=v[4];
    if(!w||!h||x+w>400||y+h>240)return 2;
    FILE *f=fopen(argv[2],"rb");
    if(!f)return 2;
    fseek(f,0,SEEK_END);long len=ftell(f);rewind(f);
    if(len<12||len>RC_LIMIT)return 2;
    uint8_t *data=malloc((size_t)len);
    if(!data||fread(data,1,(size_t)len,f)!=(size_t)len||fclose(f))return 2;
    rAt=data;rLeft=(size_t)len;
    if(!parseReplay()||replayNr!=1||replayRt[0]->logicalW!=400||replayRt[0]->logicalH!=240||cut>replayDraws)return 2;
    const ReplayOp *expected=NULL;unsigned clears=0;uint32_t seed=0;
    for(unsigned i=0;i<replayN;i++){
        ReplayOp *p=replayOps+i;
        if(p->t==RC_PLANES)expected=p;
        if(p->t==RC_CLEAR){++clears;seed=p->value;}
        if(p->t==RC_DRAW&&clears!=1)return 2;
    }
    if(!expected||clears!=1)return 2;
    uint32_t ch=0,zh=0;
    if(!playReplay(1,&ch,&zh))return 3;
    ttmClip.enabled=true;ttmClip.x0=x;ttmClip.y0=y;ttmClip.x1=x+w;ttmClip.y1=y+h;
    boundInvalidate(replayRt[0]);
    uint32_t hd[6]={0x31504c54u,x,y,w,h,seed};
    uint32_t got[6]={0};
    if(!save){
        f=fopen(argv[3],"rb");
        if(!f||fread(got,sizeof got,1,f)!=1||memcmp(hd,got,sizeof hd)||
            !transferPrefix(f,prefixColor,prefixDepth,false)||fclose(f))return 4;
    }
    prefixMode=save?1u:2u;prefixCut=cut;
    if(!playReplay(0,&ch,&zh)||ttmClip.fault)return 6;
    if(save){
        f=fopen(argv[3],"wbx");
        if(!f||fwrite(hd,sizeof hd,1,f)!=1||!transferPrefix(f,replayRt[0]->frameBuf.colorBuf,
           (uint32_t*)replayRt[0]->depth,true)||fclose(f))return 5;
    }else for(unsigned j=y;j<y+h;j++){
        size_t off=(j*400u+x)*4u;
        if(memcmp((uint8_t*)replayRt[0]->frameBuf.colorBuf+off,expected->p+off,w*4u)||
           memcmp((uint8_t*)replayRt[0]->depth+off,expected->q+off,w*4u))return 7;
    }
    printf("Exact offline %s frame %u logical bounds %u,%u %u×%u ordinal %u\\n",
           save?"prefix checkpoint":"suffix parity",replayFrame,x,y,w,h,cut);
    return 0;
}
