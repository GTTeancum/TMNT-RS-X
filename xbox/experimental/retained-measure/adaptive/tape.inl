/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Attached only after the sealed standalone TCR2 parser. */
#define TMNX_HOST_RETAINED_BENCH
#include "retained.h"
#include "presenter.h"
typedef struct {
    unsigned frame,nt,n;
    MSeed seed;
    uint8_t *backing;
    const ReplayOp *expected;
    ReplayOp witness,op[M_DRAWS];
    C3D_Tex tex[RC_TEXTURES];
    TmTd packed[RC_TEXTURES];
    MDraw draws[M_DRAWS];
    uint64_t texid[RC_TEXTURES];
} MNative;
static MNative mFrames[4];
static MRetained mRaster;
static MPage mPages[2];
static uint32_t mScan[2][640*480],rScan[2][640*480];
static TmnxScanout mScaler;
static uint64_t mNext;

static bool loadNative(MNative*f,const char*path){
    FILE*s=fopen(path,"rb"); if(!s)return false;
    if(fseek(s,0,SEEK_END)){fclose(s);return false;}
    long len=ftell(s);rewind(s);
    if(len<12||len>RC_LIMIT){fclose(s);return false;}
    f->backing=malloc((size_t)len);
    bool ok=f->backing&&fread(f->backing,1,(size_t)len,s)==(size_t)len;
    if(fclose(s)||!ok)return false;
    replayN=replayNt=replayNr=replayDraws=unpackedCount=0;
    memset(replayTex,0,sizeof replayTex);memset(replayCompact,0,sizeof replayCompact);
    rAt=f->backing;rLeft=(size_t)len;
    uint32_t color=0,depth=0;
    if(!parseReplay()||replayNr!=1||replayRt[0]->logicalW!=400||replayRt[0]->logicalH!=240||
       replayDraws>M_DRAWS||!playReplay(1,&color,&depth))return false;
    f->nt=replayNt;f->frame=replayFrame;
    memcpy(f->tex,replayTex,sizeof replayTex);memcpy(f->packed,replayCompact,sizeof replayCompact);
    unsigned clear=0;bool finished=false;
    for(unsigned i=0;i<replayN;i++){
        ReplayOp*o=replayOps+i;if(o->id)return false;
        if(o->t==RC_TARGET){if(i||o->flags)return false;}
        else if(o->t==RC_CLEAR){if(clear++||f->n||finished)return false; f->seed=(MSeed){o->value,0};}
        else if(o->t==RC_PLANES){if(finished||!clear)return false;finished=true;f->witness=*o;f->expected=&f->witness;}
        else if(o->t==RC_DRAW){
            if(clear!=1||finished)return false;
            RcDraw d;memcpy(&d,o->p,sizeof d);
            MRect b=d.angle?(MRect){0,0,400,240}:(MRect){
                clipFrom(d.left,400),clipFrom(d.top,240),
                clipFrom(d.left+d.w,400),clipFrom(d.top+d.h,240)};
            if(d.w<=0||d.h<=0)b=(MRect){0,0,0,0};
            f->draws[f->n].rect=b;f->op[f->n++]=*o;
        }
    }
    C3D_RenderTargetDelete(replayRt[0]);
    return f->expected&&f->n;
}
static bool sameSource(MNative*a,unsigned x,MNative*b,unsigned y){
    C3D_Tex*p=a->tex+x,*q=b->tex+y;
    if(p->fmt!=q->fmt||p->width!=q->width||p->height!=q->height||p->size!=q->size)return false;
    TmTd*u=a->packed+x,*v=b->packed+y;
    if(!!u->keys!=!!v->keys)return false;
    unsigned n=p->size;
    if(u->keys){n=td_rd(u->keys-8);if(n!=td_rd(v->keys-8))return false;}
    return !memcmp(p->data,q->data,n);
}
static uint64_t sourceId(const MNative*p,const ReplayOp*o){
    unsigned x=rd32(o->p);return x==UINT32_MAX?0:p->texid[x];
}
static bool match(MNative*a,const ReplayOp*p,MNative*b,const ReplayOp*q){
    return p->flags==q->flags&&p->value==q->value&&sourceId(a,p)==sourceId(b,q)&&
       !memcmp(p->p+4,q->p+4,sizeof(RcDraw)-4)&&
       !memcmp(p->q,q->q,sizeof(RcState)+(p->value?sizeof palette:0));
}
static void identities(MNative*a,MNative*prev){
    for(unsigned x=0;x<a->nt;x++){
        a->texid[x]=0;
        if(prev)for(unsigned y=0;y<prev->nt;y++)if(sameSource(a,x,prev,y)){a->texid[x]=prev->texid[y];break;}
        if(!a->texid[x])a->texid[x]=++mNext;
    }
    for(unsigned x=0;x<a->n;x++){
        MDraw*d=a->draws+x;d->identity=0;
        if(prev)for(unsigned y=0;y<prev->n;y++)if(match(a,a->op+x,prev,prev->op+y)){d->identity=prev->draws[y].identity;break;}
        if(!d->identity)d->identity=++mNext;
    }
}
static bool mRender(void *p,unsigned i,MRect b,MPlanes*base,uint32_t*maximum,unsigned*nc,unsigned*px){
    MNative*f=p;ReplayOp*op=f->op+i;RcDraw a;RcState z;
    (void)base;
    const unsigned c0=mPackedCalls,p0=mPackedPixels;
    memcpy(&a,op->p,sizeof a);memcpy(&z,op->q,sizeof z);
    C3D_Tex*t=a.texture==UINT32_MAX?NULL:replayTex+a.texture;
    if(t)t->filter=(uint8_t)op->flags;
    Draw draw={.texture=t,.uv=a.uv,.tint=a.tint,.left=a.left,.top=a.top,.w=a.w,.h=a.h,.angle=a.angle,.cx=a.cx,.cy=a.cy,.z=a.z,.color=a.color,.flipX=a.flip_x,.flipY=a.flip_y};
    s=(State){.depth=z.depth,.alpha=z.alpha,.zFunc=z.z_func,.zMask=z.z_mask,.aFunc=z.a_func,.aRef=z.a_ref,.srcRgb=z.src_rgb,.dstRgb=z.dst_rgb,.srcA=z.src_a,.dstA=z.dst_a,.blend=z.blend,.tint=z.tint};
    memcpy(s.env,z.env,sizeof z.env);
    palKey=op->value?(const uint8_t*)palette:NULL;
    if(palKey)memcpy(palette,op->q+sizeof z,sizeof palette);
    ttmClip.x0=b.x0;ttmClip.x1=b.x1;ttmClip.y0=b.y0;ttmClip.y1=b.y1;
    if(maximum){
        /* Depth upper bound belongs to the same tile and exact snapshot;
           no stale value is borrowed from the output/source pointer. */
        wholeDepth[0]=(WholeDepth){target,target->depth,*maximum};
    }
    paint(&draw);
    if(maximum)*maximum=wholeDepth[0].maximum;
    *nc=mPackedCalls-c0;*px=mPackedPixels-p0;
    return !ttmClip.fault;
}
static int tapeMain(int n,char**v,bool adaptive){
    if(n<5||n>7)return 2;
    unsigned tw=atoi(v[1]),th=atoi(v[2]);
    if(!mGrid(&mRaster,tw,th))return 2;
    for(int i=3;i<n;i++){
        MNative*f=mFrames+i-3;
        if(!loadNative(f,v[i])||(i>3&&f->frame!=f[-1].frame+1))return 4;
    }
    target=targetNew(400,240,400,240);if(!target)return 3;
    uint32_t *dst=target->frameBuf.colorBuf,*dep=(uint32_t*)target->depth;
    printf("run,frame,identity_ns,cpu_raster_ns,cpu_scan_ns,plan_ns,tile_replay_ns,tile_scan_ns,unchanged,prefix,reset,full_samples,suffix_samples,full_packed,full_packed_pixels,tile_packed,tile_packed_pixels,checkpoint_bytes,scan_pixels,admission\n");
    /* Each repetition starts cold. No invented frame between adjacent
       tapes and no artificially steady two-frame period on scanout pages. */
    for(unsigned pass=0;pass<12;pass++){
        bool seedTried=false;
        mRaster.valid=false;mPages[0].valid=mPages[1].valid=false;
        for(int i=0;i<n-3;i++){
            const unsigned q=i&1u;MSample m={0};MNative*f=mFrames+i;
            uint64_t t=nowThread();identities(f,i?f-1:NULL);uint64_t idNs=nowThread()-t;
            memcpy(replayTex,f->tex,sizeof replayTex);memcpy(replayCompact,f->packed,sizeof replayCompact);unpackedCount=f->nt;
            uint64_t baseline=0,scan=0;
            unsigned bc=0,bp=0;enum MAdmission mode=M_RETAINED;
            /* Alternate control/candidate order for CPU frequency bias. */
            for(unsigned order=0;order<2;order++){
                ttmClip.fault=false;boundInvalidate(target);
                if(!(order^(pass&1))){
                    target->frameBuf.colorBuf=dst;target->depth=(float *)dep;
                    const MRect full={0,0,400,240};
                    t=nowThread();ttmClip.enabled=false;
                    C2D_TargetClear(target,f->seed.rgba);
                    for(unsigned k=0;k<f->n;k++){
                        unsigned d,e;if(!mRender(f,k,full,NULL,NULL,&d,&e))return 6;bc+=d;bp+=e;
                    }
                    baseline=nowThread()-t;t=nowThread();
                    if(!tmnxScanoutBlit(&mScaler,rScan[q],640,dst,400,400,240,i<2))return 6;
                    scan=nowThread()-t;
                }else{
                    target->frameBuf.colorBuf=mRaster.pixels.rgba;target->depth=(float *)mRaster.pixels.d24;
                    if(adaptive){
                        bool binned=false;uint16_t cut[M_CELLS];
                        t=nowThread();mode=mADM(&mRaster,f->draws,f->n,f->seed,&binned,seedTried,cut);m.plan_ns+=nowThread()-t;

                        if(mode!=M_RETAINED){
                            const MRect full={0,0,400,240};
                            t=nowThread();ttmClip.enabled=false;
                            uint16_t head[M_DRAWS+1],links[M_CELLS];
                            if(mode==M_DIRECT_COLD||mode==M_DIRECT_CHANGED)seedTried=false;
                            if(mode==M_DIRECT_SEED){
                                seedTried=true;
                                memset(head,0,(f->n+1)*sizeof head[0]);
                                const MOrder *o=mRaster.order+(mRaster.side^1);
                                for(unsigned j=0;j<mRaster.cols*mRaster.rows;j++)if(cut[j]){
                                    unsigned after=o->ord[o->list[j].begin+cut[j]-1]+1u;
                                    links[j]=head[after];head[after]=j+1;
                                }
                            }
                            C2D_TargetClear(target,f->seed.rgba);
                            for(unsigned k=0;k<f->n;k++){
                                unsigned d,e;if(!mRender(f,k,full,NULL,NULL,&d,&e))return 6;
                                m.packed_passes+=d;m.packed_pixels+=e;
                                if(mode==M_DIRECT_SEED&&head[k+1]){
                                    const WholeDepth *bd=boundFind(target);
                                    if(!bd)return 6;
                                    for(unsigned h=head[k+1];h;h=links[h-1]){
                                        const MRect b=mCell(&mRaster,h-1);
                                        mTransfer(&mRaster.check,&mRaster.pixels,b);
                                        mRaster.prefixMaximum[h-1]=bd->maximum;
                                        m.checkpoint_bytes+=mSize(b)*8u;
                                    }
                                }
                            }
                            mPublishDirect(&mRaster,f->seed,mode,cut,binned);
                            m.paint_ns+=nowThread()-t;t=nowThread();
                            /* Direct fallback uses the production full scaler.
                               Poison a retained page's previously tracked pixels. */
                            mPages[q].valid=false;
                            if(!tmnxScanoutBlit(&mScaler,mScan[q],640,mRaster.pixels.rgba,400,400,240,i<2))return 6;
                            m.scan_pixels=640u*(i<2?480u:384u);m.scan_ns+=nowThread()-t;
                        }
                    }
                    if(mode==M_RETAINED){
                        ttmClip.enabled=true;
                        if(!mRetain(&mRaster,f->seed,f->draws,f->n,mRender,f,nowThread,&m)||
                           !mPresent(mPages+q,mScan[q],640u*480u,(MLayout){q+1,1,640,640,480,0,48,640,384},
                                     &mRaster,false,nowThread,&m))return 6;
                    }

                }
            }
            if(memcmp(dst,f->expected->p,sizeof mRaster.pixels.rgba)||memcmp(dep,f->expected->q,sizeof mRaster.pixels.d24)||
               memcmp(dst,mRaster.pixels.rgba,sizeof mRaster.pixels.rgba)||memcmp(dep,mRaster.pixels.d24,sizeof mRaster.pixels.d24)||
               memcmp(mScan[q],rScan[q],sizeof mScan[q])){fprintf(stderr,"exact logical/scanout mismatch at frame %u\n",f->frame);return 7;}
            printf("%u,%u,%llu,%llu,%llu,%llu,%llu,%llu,%u,%u,%u,%llu,%llu,%u,%u,%u,%u,%llu,%u,%u\n",
                 pass,f->frame,(unsigned long long)idNs,(unsigned long long)baseline,(unsigned long long)scan,
                 (unsigned long long)m.plan_ns,(unsigned long long)m.paint_ns,(unsigned long long)m.scan_ns,
                 m.reuse,m.retained,m.rebuild,(unsigned long long)m.pixels_full,(unsigned long long)m.pixels_suffix,
                 bc,bp,m.packed_passes,m.packed_pixels,(unsigned long long)m.checkpoint_bytes,m.scan_pixels,(unsigned)mode);
        }
    }
    target->frameBuf.colorBuf=dst;target->depth=(float *)dep;
    C3D_RenderTargetDelete(target);
    return 0;
}
