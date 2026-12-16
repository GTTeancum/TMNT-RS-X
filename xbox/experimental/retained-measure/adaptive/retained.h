/* SPDX-License-Identifier: GPL-3.0-or-later
 * Detached host candidate. No CPU/Xbox ordinary build should include this. */
#ifndef TMNX_HOST_RETAINED_BENCH
#error detached host benchmark only
#endif
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

enum { M_W=400,M_H=240,M_PIX=M_W*M_H,M_CELLS=384,M_LINK=32768,M_DRAWS=8192 };
typedef struct { unsigned x0,y0,x1,y1; } MRect;
typedef struct { MRect rect; uint64_t identity; } MDraw;
typedef struct { uint32_t rgba,d24; } MSeed;
typedef struct { uint32_t rgba[M_PIX],d24[M_PIX]; } MPlanes;
typedef struct { unsigned begin,n; } MList;
typedef struct { MList list[M_CELLS]; uint16_t ord[M_LINK]; uint64_t id[M_LINK]; } MOrder;
typedef struct {
    unsigned tw,th,cols,rows,side;
    MSeed seed;
    uint64_t epoch,generation[M_CELLS];
    unsigned pref[M_CELLS];
    uint32_t prefixMaximum[M_CELLS];
    bool valid;
    MOrder order[2];
    MPlanes pixels,check;
} MRetained;
typedef struct {
    uint64_t plan_ns,paint_ns,scan_ns;
    uint64_t pixels_full,pixels_suffix,checkpoint_bytes;
    unsigned reuse,retained,rebuild,passes,packed_passes,packed_pixels,scan_pixels;
} MSample;
typedef struct {
    uint64_t surfaceLife,sampleLife; /* nonzero, controlled by the owner */
    unsigned pitch,w,h,x,y,vieww,viewh;
} MLayout;
typedef struct { MLayout layout; uint64_t gen[M_CELLS]; uint32_t *surface; unsigned cells,tw,th; bool valid; } MPage;
/* identity can be reused across frames ONLY after exact byte comparison of
 * descriptor, texture content/format/sampler, source palette and state. A hash
 * or pointer alone is not identity. Inputs must be stable through this call.
 * paint selects by original draw ordinal and clips without rephasing UVs.
 * Caller reports actual packed-path entries (not bbox guesses) via this API. */
typedef bool (*MPaint)(void*,unsigned,MRect,MPlanes*,uint32_t*,unsigned*,unsigned*);
typedef uint64_t (*MClock)(void);
static inline unsigned mMin(unsigned a,unsigned b){return a<b?a:b;}
static inline unsigned mMax(unsigned a,unsigned b){return a>b?a:b;}
static inline bool mEmpty(MRect b){return b.x0>=b.x1||b.y0>=b.y1;}
static inline MRect mIntersect(MRect a,MRect b){
    return (MRect){mMax(a.x0,b.x0),mMax(a.y0,b.y0),mMin(a.x1,b.x1),mMin(a.y1,b.y1)};
}
static inline unsigned mSize(MRect r){return mEmpty(r)?0:(r.x1-r.x0)*(r.y1-r.y0);}
static inline MRect mCell(const MRetained*r,unsigned k){
    unsigned x=(k%r->cols)*r->tw,y=(k/r->cols)*r->th;
    return (MRect){x,y,mMin(x+r->tw,M_W),mMin(y+r->th,M_H)};
}
static inline bool mGrid(MRetained*r,unsigned tw,unsigned th){
    if(!r||!tw||!th||tw>M_W||th>M_H)return false;
    unsigned a=(M_W+tw-1)/tw,b=(M_H+th-1)/th;
    if(a*b>M_CELLS)return false;
    if(r->tw!=tw||r->th!=th)r->valid=false;
    r->tw=tw;r->th=th;r->cols=a;r->rows=b;return true;
}
static inline bool mBin(MRetained*r,MOrder*o,const MDraw*d,size_t n){
    unsigned ncell=r->rows*r->cols,at=0,cursor[M_CELLS];
    if(!ncell||ncell>M_CELLS||n>M_DRAWS||(!d&&n))return false;
    memset(o->list,0,ncell*sizeof(o->list[0]));
    for(unsigned pass=0;pass<2;pass++){
        for(unsigned j=0;j<n;j++){
            MRect v=d[j].rect;
            if(!d[j].identity||v.x0>v.x1||v.y0>v.y1||v.x1>M_W||v.y1>M_H)return false;
            if(mEmpty(v))continue;
            for(unsigned y=v.y0/r->th;y<=(v.y1-1)/r->th;y++)for(unsigned x=v.x0/r->tw;x<=(v.x1-1)/r->tw;x++){
                unsigned t=y*r->cols+x;
                if(!pass)o->list[t].n++;
                else{ unsigned q=cursor[t]++;o->ord[q]=(uint16_t)j;o->id[q]=d[j].identity; }
            }
        }
        if(!pass)for(unsigned k=0;k<ncell;k++){
            cursor[k]=o->list[k].begin=at;
            if(o->list[k].n>M_LINK-at)return false;
            at+=o->list[k].n;
        }
    }
    return true;
}
static inline void mClear(MPlanes*p,MSeed s,MRect b){
    for(unsigned y=b.y0;y<b.y1;y++)for(unsigned x=b.x0;x<b.x1;x++){
        unsigned k=y*M_W+x;p->rgba[k]=s.rgba;p->d24[k]=s.d24;
    }
}
static inline void mTransfer(MPlanes*to,const MPlanes*from,MRect b){
    for(unsigned y=b.y0;y<b.y1;y++){
        unsigned k=y*M_W+b.x0; size_t n=(b.x1-b.x0)*sizeof(uint32_t);
        memcpy(to->rgba+k,from->rgba+k,n);memcpy(to->d24+k,from->d24+k,n);
    }
}
static inline bool mRetain(MRetained*r,MSeed seed,const MDraw*d,size_t n,MPaint paint,void*ctx,MClock clock,MSample*m){
    uint64_t t=clock(); unsigned planned[M_CELLS],changed[M_CELLS];
    bool prior=r->valid&&r->seed.rgba==seed.rgba&&r->seed.d24==seed.d24;
    unsigned nc=r->rows*r->cols;
    MOrder *old=r->order+r->side,*o=r->order+(1^r->side);
    r->valid=false;
    if(!mBin(r,o,d,n)||r->epoch==UINT64_MAX)return false;
    for(unsigned k=0;k<nc;k++){
        MList a=old->list[k],b=o->list[k];
        unsigned i=0;
        if(prior)while(i<a.n&&i<b.n&&old->id[a.begin+i]==o->id[b.begin+i])i++;
        if(prior&&i==a.n&&i==b.n){ m->reuse++;changed[k]=0; }
        else if(prior&&r->pref[k]&&r->pref[k]<=i){m->retained++;changed[k]=1;}
        else{m->rebuild++;changed[k]=2;}
        planned[k]=changed[k]==1?r->pref[k]:0;
    }
    m->plan_ns+=clock()-t;t=clock();
    for(unsigned k=0;k<nc;k++){
        MRect b=mCell(r,k); MList a=o->list[k];
        for(unsigned j=0;j<a.n;j++)m->pixels_full+=mSize(mIntersect(b,d[o->ord[a.begin+j]].rect));
        if(!changed[k])continue;
        uint32_t maxD=seed.d24;
        if(changed[k]==1){
            maxD=r->prefixMaximum[k];
            mTransfer(&r->pixels,&r->check,b);
            m->checkpoint_bytes+=mSize(b)*8u;
        }else{
            mClear(&r->pixels,seed,b);
            r->pref[k]=a.n/2; /* fixed auditable policy, no lookahead */
        }
        for(unsigned j=planned[k];j<a.n;j++){
            unsigned u=o->ord[a.begin+j];
            unsigned actual=0,samples=0;
            if(!paint(ctx,u,b,&r->pixels,&maxD,&actual,&samples))return false;
            m->passes++;m->packed_passes+=actual;m->packed_pixels+=samples;
            m->pixels_suffix+=mSize(mIntersect(b,d[u].rect));
            if(changed[k]==2&&j+1==r->pref[k]){
                mTransfer(&r->check,&r->pixels,b);
                r->prefixMaximum[k]=maxD;
                m->checkpoint_bytes+=mSize(b)*8u;
            }
        }
        r->generation[k]=r->epoch+1;
    }
    r->epoch++;r->seed=seed;r->side^=1;r->valid=true;
    m->paint_ns+=clock()-t;return true;
}
static inline bool mSame(const MLayout*a,const MLayout*b){
    return a->surfaceLife==b->surfaceLife&&a->sampleLife==b->sampleLife&&a->pitch==b->pitch&&
           a->w==b->w&&a->h==b->h&&a->x==b->x&&a->y==b->y&&a->vieww==b->vieww&&a->viewh==b->viewh;
}
/* Actual stores into one of two separate page buffers; top-left 0xAABBGGRR
 * logical input, opaque 0xFFRRGGBB output. Modelling data movement only:
 * never implies xemu/CPU cache, CRTC or vblank speed. */
static inline bool mPresent(MPage*p,uint32_t*dst,size_t length,MLayout l,const MRetained*r,
                            bool full,MClock clock,MSample*m){
    unsigned n=r->cols*r->rows;
    uint64_t t=clock();
    bool warm=p->valid&&p->surface==dst&&mSame(&p->layout,&l)&&p->cells==n&&p->tw==r->tw&&p->th==r->th;
    p->valid=false;
    if(!r->valid||!dst||!l.surfaceLife||!l.sampleLife||!l.vieww||!l.viewh||l.w>1920||l.h>1080||
       l.pitch<l.w||l.x>l.w||l.y>l.h||l.vieww>l.w-l.x||l.viewh>l.h-l.y||l.pitch>length/l.h)return false;
    if(!warm||full){
        /* Clear only bars, never material already guaranteed overwritten. */
        for(unsigned y=0;y<l.h;y++){
            unsigned a=y<l.y||y>=l.y+l.viewh?l.w:l.x;
            for(unsigned i=0;i<a;i++)dst[(size_t)y*l.pitch+i]=0xff000000u;
            m->scan_pixels+=a;
            if(a<l.w){unsigned z=l.x+l.vieww;for(unsigned i=z;i<l.w;i++)dst[(size_t)y*l.pitch+i]=0xff000000u;m->scan_pixels+=l.w-z;}
        }
    }
    /* Separable mapping. Lead/finish for each tile costs fixed work, not
     * 307,200 dirty checks. These bounds use the same integer center map. */
    unsigned x[M_W+1],y[M_H+1],px=0,py=0;
    for(unsigned i=0;i<=M_W;i++){while(px<l.vieww&&((2u*px+1)*M_W)/(2u*l.vieww)<i)px++;x[i]=px;}
    for(unsigned i=0;i<=M_H;i++){while(py<l.viewh&&((2u*py+1)*M_H)/(2u*l.viewh)<i)py++;y[i]=py;}
    uint16_t cx[1920],cy[1080];
    for(unsigned i=0;i<l.vieww;i++)cx[i]=(uint16_t)(((2u*i+1)*M_W)/(2u*l.vieww));
    for(unsigned i=0;i<l.viewh;i++)cy[i]=(uint16_t)(((2u*i+1)*M_H)/(2u*l.viewh));
    uint32_t span[1920];
    for(unsigned k=0;k<n;k++){
        if(!full&&warm&&p->gen[k]==r->generation[k])continue;
        MRect q=mCell(r,k);
        unsigned prev=UINT32_MAX;
        for(unsigned j=y[q.y0];j<y[q.y1];j++){
            unsigned sy=cy[j],outY=l.y+j;
            if(sy!=prev){
                prev=sy;
                for(unsigned i=x[q.x0];i<x[q.x1];i++){
                    uint32_t s=r->pixels.rgba[sy*M_W+cx[i]];
                    span[i]=0xff000000u|((s&255u)<<16)|(s&65280u)|((s>>16)&255u);
                }
            }
            memcpy(dst+(size_t)outY*l.pitch+l.x+x[q.x0],span+x[q.x0],
                   (x[q.x1]-x[q.x0])*sizeof(*dst));
        }
        m->scan_pixels+=(y[q.y1]-y[q.y0])*(x[q.x1]-x[q.x0]);p->gen[k]=r->generation[k];
    }
    p->layout=l;p->surface=dst;p->cells=n;p->tw=r->tw;p->th=r->th;p->valid=true;
    m->scan_ns+=clock()-t;return true;
}

/* Host-only adaptive proof. Reject cold/scroll before any retained pixels,
 * dictionary rephase, or checkpoint writes. The exact draw IDs and current
 * ordered contribution lists define stability, not a room/sprite/camera
 * exception. Two arithmetic bounds are policy guards, not time predictions. */
enum MAdmission { M_DIRECT_COLD, M_DIRECT_CHANGED, M_DIRECT_SEED, M_RETAINED, M_DIRECT_UNFIT };
static inline enum MAdmission mADM(MRetained*r,const MDraw*d,unsigned n,MSeed seed, bool*binned,bool seedTried,uint16_t *cut){
    unsigned area=0,nc=r->cols*r->rows,shadows=0;
    uint64_t total=0,knownSuffix=0,actualSuffix=0;
    MOrder *old=r->order+r->side,*o=r->order+(r->side^1);
    *binned=mBin(r,o,d,n);
    if(!*binned||!r->valid||r->seed.rgba!=seed.rgba||r->seed.d24!=seed.d24||r->epoch==UINT64_MAX)
        return M_DIRECT_COLD;
    for(unsigned k=0;k<nc;k++){
        const MList a=old->list[k],b=o->list[k];
        unsigned j=0;
        while(j<a.n&&j<b.n&&old->id[a.begin+j]==o->id[b.begin+j])j++;
        const MRect tile=mCell(r,k);cut[k]=0;
        if(j==a.n&&j==b.n){area+=mSize(tile);continue;}
        cut[k]=j;
        unsigned save=r->pref[k]&&r->pref[k]<=j?r->pref[k]:0;
        shadows+=save!=0;
        for(unsigned i=0;i<b.n;i++){
            const unsigned px=mSize(mIntersect(tile,d[o->ord[b.begin+i]].rect));
            total+=px;if(i>=j)knownSuffix+=px;if(i>=save)actualSuffix+=px;
        }
    }
    if(area<M_PIX/2||knownSuffix*2>total)return M_DIRECT_CHANGED;
    if(area==M_PIX||((shadows!=0)&&actualSuffix*2<=total))return M_RETAINED;
    return seedTried?M_DIRECT_UNFIT:M_DIRECT_SEED;
}
static inline void mPublishDirect(MRetained*r,MSeed seed,enum MAdmission mode,const uint16_t *cut,bool ok){
    unsigned nc=r->cols*r->rows;
    r->valid=false;
    if(!ok||r->epoch==UINT64_MAX)return;
    for(unsigned k=0;k<nc;k++){
        r->generation[k]=r->epoch+1;r->pref[k]=mode==M_DIRECT_SEED?cut[k]:0;
    }
    r->epoch++;r->side^=1;r->seed=seed;r->valid=true;
}
