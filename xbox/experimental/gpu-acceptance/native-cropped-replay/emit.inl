/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Private: emits original sampled source pixels; never publish output. */
#include "replay-wire.h"
#include <zlib.h>
typedef struct {
    TxWindow real;
    const C3D_Tex *t;
    uint32_t id;
    bool valid;
    PrTexture wire;
    uint8_t *converted;
    unsigned colors;
    uint32_t color[256];
} PrHostTex;
static PrHostTex pe[2][RC_TEXTURES+1];
static uint32_t pePal[PR_PAL][256],prNext;
typedef struct {uint32_t tex,pal,mask,aFunc,aRef,zFunc,z24;float x0,y0,x1,y1,u0,v0,u1,v1;} PrDraw;
_Static_assert(sizeof(PrDraw)==60,"private descriptor ABI");
static PrDraw peDraw[PR_DRAWS];
static unsigned axGpu(unsigned v,unsigned width,unsigned height,bool y){
    unsigned bit=1,out=0;
    for(unsigned k=1;k<width||k<height;k<<=1){
        if(k<width){if(!y&&(v&k))out|=bit;bit<<=1;}
        if(k<height){if(y&&(v&k))out|=bit;bit<<=1;}
    }
    return out;
}
static unsigned emitCmp(unsigned n) {return n==GPU_GREATER?2:n==GPU_GEQUAL?1:0;}
static bool validCmp(unsigned n){return n==GPU_ALWAYS||n==GPU_GEQUAL||n==GPU_GREATER;}
static uint32_t gpuArg(uint32_t c){return (c&0xff00ff00u)|((c>>16)&255u)|((c&255u)<<16);}
static unsigned prCrc(const void *p,unsigned n){return (unsigned)crc32(0,p,n);}
static bool peTex(PrHostTex *o,C3D_Tex*t,TxWindow w){
    if(!w.w)w=(TxWindow){0,0,t->width,t->height};
    unsigned n=w.w*w.h;o->converted=malloc(n);if(!o->converted)return false;
    o->real=w;o->t=t;o->valid=true;
    bool indexed=t->fmt==GPU_L4||t->fmt==GPU_L8,a8=t->fmt==GPU_A8;
    if(!indexed&&!a8&&t->fmt!=GPU_RGBA4&&t->fmt!=GPU_RGBA5551)return false;
    td_use(t);
    const TmTd*m=td_current;const uint8_t *d=t->data;
    for(unsigned y=0;y<w.h;y++)for(unsigned x=0;x<w.w;x++){
        unsigned at=tiledY(y+w.y,t->width)+tiledX(x+w.x),idx=0;
        if(t->fmt==GPU_L8)idx=m?td_byte(m,at):d[at];
        else if(t->fmt==GPU_L4)idx=(d[at>>1]>>((at&1u)*4u))&15u;
        else if(a8)idx=d[at];
        else{
            uint32_t s=textureColor(d,t->fmt,at,NULL);
            if((s>>24)&&(s>>24)!=255)return false;
            while(idx<o->colors&&o->color[idx]!=s)idx++;
            if(idx==o->colors){if(idx==256)return false;o->color[o->colors++]=s;}
        }
        o->converted[axGpu(x,w.w,w.h,false)|axGpu(y,w.w,w.h,true)]=(uint8_t)idx;
    }
    o->wire=(PrTexture){0,w.w,w.h,a8?0x19u:0x0bu,n,prCrc(o->converted,n)};
    return true;
}
static bool putPr(FILE*f,const void*p,size_t n){return fwrite(p,1,n,f)==n;}
#define FAIL() do {fprintf(stderr,"private GPU frame %u admission failed at line %d\n",f->frame,__LINE__);return false;}while(0)
static bool emitFrame(FILE*out,MNative*f,MNative *prev,Plan*p,unsigned index,unsigned role){
    PrHostTex*t=pe[index&1],*old=pe[1^(index&1)];
    for(unsigned z=0;z<=RC_TEXTURES;z++){free(t[z].converted);t[z]=(PrHostTex){0};}
    memcpy(replayTex,f->tex,sizeof replayTex);memcpy(replayCompact,f->packed,sizeof replayCompact);unpackedCount=f->nt;
    unsigned nTex=0,np=0,nq=0,live=0,miss=0,reuse=0,pinned=0,retired=0;
    bool previousCredit[RC_TEXTURES+1]={0};
    for(unsigned i=0;i<f->nt;i++)if(p->t[i].used){
        /* Match exact authored ranges; the runtime demo also checks CRC, dims,
           creation epoch and overlapping pinned working set. No pointer IDs. */
        TxWindow w=p->t[i].small;
        if(prev)for(unsigned j=0;j<prev->nt;j++)if(old[j].valid&&!previousCredit[j]&&sameSource(prev,j,f,i)){
            if(old[j].real.x==0&&old[j].real.y==0&&old[j].real.w==f->tex[i].width&&old[j].real.h==f->tex[i].height&&!w.w)
                w=old[j].real;
            else if(cropPass(p,i,f->tex+i,old[j].real))w=old[j].real;
            if(!w.w||!windowEqual(w,old[j].real))continue;
            t[i].id=old[j].id;previousCredit[j]=true;reuse+=pages(old[j].wire.bytes);break;
        }
        if(!peTex(t+i,replayTex+i,w))FAIL();
        if(!t[i].id)t[i].id=++prNext;
        t[i].wire.id=t[i].id;t[i].id=t[i].wire.id;nTex++;live+=pages(t[i].wire.bytes);
    }
    unsigned solid=f->nt;
    for(unsigned j=0;j<f->n;j++){
        ReplayOp*o=f->op+j;RcDraw d;RcState b;memcpy(&d,o->p,sizeof d);memcpy(&b,o->q,sizeof b);
        if(d.w<=0||d.h<=0||!(b.z_mask&(GPU_WRITE_COLOR|GPU_WRITE_DEPTH)))continue;
        if(d.angle||!allSolid(&d.tint))FAIL();
        Draw z={.uv=d.uv,.tint=d.tint,.left=d.left,.top=d.top,.w=d.w,.h=d.h,.angle=d.angle,.cx=d.cx,.cy=d.cy,.z=d.z,.color=d.color,.flipX=d.flip_x,.flipY=d.flip_y};
        float l1,h1,l2,h2;bounds(&z,1.f,0.f,&l1,&h1,&l2,&h2);
        int l=clipFrom(l1,400),h=clipFrom(l2,400),y=clipFrom(h1,240),e=clipFrom(h2,240);
        if(l>=h||y>=e)continue;
        if(nq==PR_DRAWS)FAIL();
        bool col=(b.z_mask&GPU_WRITE_COLOR)!=0,dep=(b.z_mask&GPU_WRITE_DEPTH)!=0;
        bool normal=b.src_rgb==GPU_SRC_ALPHA&&b.src_a==GPU_SRC_ALPHA&&b.dst_rgb==GPU_ONE_MINUS_SRC_ALPHA&&b.dst_a==GPU_ONE_MINUS_SRC_ALPHA;
        bool pre=b.src_rgb==GPU_ONE&&b.src_a==GPU_ONE&&b.dst_rgb==GPU_ONE_MINUS_SRC_ALPHA&&b.dst_a==GPU_ONE_MINUS_SRC_ALPHA;
        if((col&&!normal&&!pre)||(b.depth&&!validCmp(b.z_func))||
           (b.alpha&&(!validCmp(b.a_func)||b.a_ref<0||b.a_ref>255)))FAIL();
        PrDraw w={0,0,(col?1u:0u)|(dep?2u:0u)|(pre?8u:0u),b.alpha?emitCmp(b.a_func):0u,b.alpha?(unsigned)b.a_ref:0u,b.depth?emitCmp(b.z_func):0u,
            depthValue(d.z),(float)l,(float)y,(float)h,(float)e,0,0,0,0};
        uint32_t pc[256]={0};bool pal=true;
        if(d.texture==UINT32_MAX){
            const unsigned a=d.color>>24;
            if(b.alpha&&!testValue(a,(unsigned)b.a_ref,b.a_func))continue;
            if(!dep&&!a&&!pre)continue;
            if(!t[solid].valid){
                t[solid].converted=calloc(64,1);if(!t[solid].converted)FAIL();
                t[solid].valid=true;t[solid].id=prev&&old[prev->nt].valid?old[prev->nt].id:++prNext;
                if(prev&&old[prev->nt].valid){previousCredit[prev->nt]=true;reuse+=4096;}
                t[solid].wire=(PrTexture){t[solid].id,8,8,0x0b,64,prCrc(t[solid].converted,64)};nTex++;live+=4096;
            }
            w.tex=t[solid].wire.id;w.u0=w.u1=w.v0=w.v1=.0625f;
            pc[0]=gpuArg(d.color);
        }else{
            const unsigned k=d.texture;PrHostTex*s0=t+k;C3D_Tex*t0=replayTex+k;Nv2Draw fit;WCrop c;
            if(!s0->valid||o->flags!=GPU_NEAREST||!wcoords(&z,t0,l,h,y,e,&fit,&c))FAIL();
            w.tex=s0->wire.id;w.u0=fit.u0;w.u1=fit.u1;w.v0=fit.v0;w.v1=fit.v1;
            bool sw=d.uv.top<d.uv.bottom;TxWindow q=s0->real;if(sw)w.mask|=4;
            if(q.x||q.y||q.w!=t0->width||q.h!=t0->height){
                if(!tmxWindowAxis(h-l,sw?t0->height:t0->width,sw?q.y:q.x,sw?q.h:q.w,fit.u0,fit.u1,&w.u0,&w.u1)||
                   !tmxWindowAxis(e-y,sw?t0->width:t0->height,sw?q.x:q.y,sw?q.w:q.h,fit.v0,fit.v1,&w.v0,&w.v1))FAIL();
            }
            if(t0->fmt==GPU_A8){
                if(col||d.tint.corners[0].color>>24!=255||d.tint.corners[0].blend||
                   b.env[4].rgbFunc||b.env[4].alphaFunc||b.env[5].rgbFunc||b.env[5].alphaFunc)FAIL();
                pal=false;
            }else{
                const unsigned weight=(unsigned)(255*d.tint.corners[0].blend+0.5f);
                if(!isfinite(d.tint.corners[0].blend)||d.tint.corners[0].blend<0||d.tint.corners[0].blend>1)FAIL();
                s=(State){.tint=b.tint};memcpy(s.env,b.env,sizeof b.env);
                const bool index=t0->fmt==GPU_L4||t0->fmt==GPU_L8;
                if(index&&!o->value)FAIL();
                bool used[256]={0};
                for(unsigned u=0;u<s0->wire.bytes;u++)used[s0->converted[u]]=true;
                for(unsigned i=0;i<256;i++)if(used[i]){
                    uint32_t c=index?rd32(o->q+sizeof b+4*i):s0->color[i];
                    pc[i]=gpuArg(shade(c,d.tint.corners[0].color,(int)weight));
                }
            }
        }
        if(pal){unsigned a=0;while(a<np&&memcmp(pePal[a],pc,sizeof pc))a++;
            if(a==np){if(np==PR_PAL)FAIL();memcpy(pePal[np++],pc,sizeof pc);}w.pal=a;
        }
        peDraw[nq++]=w;
    }
    if(prev)for(unsigned j=0;j<=prev->nt;j++)if(old[j].valid&&!previousCredit[j])retired+=pages(old[j].wire.bytes);
    miss=live-reuse;pinned=live+retired;
    if(!nq||nTex>PR_TEX||live>PR_CAP||pinned>PR_CAP)FAIL();
    PrFrame hdr={f->frame,nq,np,nTex,gpuArg(f->seed.rgba),f->seed.d24,
                 prCrc(f->expected->p,4u*PR_PIXELS),prCrc(f->expected->q,4u*PR_PIXELS)};
    if(!putPr(out,&hdr,sizeof hdr)||!putPr(out,peDraw,nq*sizeof(peDraw[0]))||!putPr(out,pePal,np*sizeof pePal[0]))FAIL();
    for(unsigned j=0;j<=f->nt;j++)if(t[j].valid)
        if(!putPr(out,&t[j].wire,sizeof t[j].wire)||!putPr(out,t[j].converted,t[j].wire.bytes))FAIL();
    if(!putPr(out,f->expected->p,4u*PR_PIXELS)||!putPr(out,f->expected->q,4u*PR_PIXELS))FAIL();
    printf("frame=%u role=%u draws=%u palettes=%u selected=%u live=%u possible_overlap=%u upload_new=%u source_same=%u\n",
           f->frame,role,nq,np,nTex,live,pinned,miss,reuse);
    return true;
}
#undef FAIL
static int emitMain(int n,char **v){
    if(n!=8||strcmp(v[2],"2")&&strcmp(v[2],"3"))return 2;
    const unsigned role=v[2][0]-'0';
    for(unsigned j=0;j<4;j++)if(!loadNative(mFrames+j,v[j+4])||
       (j&&mFrames[j].frame!=mFrames[j-1].frame+1))return 3;
    for(unsigned j=0;j<4;j++){framePlan(mFrames+j,plans+j);if(plans[j].fail||plans[j].nonbinary)return 4;}
    FILE*out=fopen(v[3],"wbx");if(!out)return 5;
    PrHeader h={PR_MAGIC,PR_LOCAL_VERSION,4,role};bool ok=putPr(out,&h,sizeof h);
    for(unsigned j=0;j<4&&ok;j++)ok=emitFrame(out,mFrames+j,j?mFrames+j-1:NULL,plans+j,j,role);
    if(fclose(out)||!ok)return 6;
    return 0;
}
