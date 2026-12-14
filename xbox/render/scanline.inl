/*
 * Exact axis-aligned sampler: transform each independent screen axis once.
 * Keep the baseline's fixed-point conversion and horizontal-then-vertical
 * interpolation order (including rounding). No substitutions to texture,
 * image, gameplay state, alpha, depth/blend state, or draw order.
 */
typedef struct {unsigned a,b,f;} TmnxCoord;
typedef struct {
    const C3D_Tex *tex;
    const uint32_t *decoded;
    const uint32_t *pal;
} TmnxSampler;
static inline TmnxCoord coordAt(float d,unsigned lim,bool linear) {
    int f=fixed(d);
    if(!linear)return (TmnxCoord){.a=clampIndex(f>>16,lim),.b=0,.f=0};
    f-=32768;
    int i=f>>16;
    return (TmnxCoord){.a=clampIndex(i,lim),.b=clampIndex(i+1,lim),.f=(unsigned)(f>>8)&255u};
}
static inline unsigned colAt(const TmnxSampler *samp,unsigned x) {
    return samp->decoded?x:tiledX(x);
}
static inline unsigned rowAt(const TmnxSampler *samp,unsigned y) {
    return samp->decoded?y*samp->tex->width:tiledY(y,samp->tex->width);
}
static inline uint32_t getAt(const TmnxSampler *samp,unsigned at) {
    return samp->decoded?samp->decoded[at]:td_color(samp->tex->data,samp->tex->fmt,at,samp->pal);
}
static inline uint32_t sourceModAlpha(uint32_t src,unsigned a) {
    return (src&0xffffffu)|(mul8(src>>24,a)<<24);
}
static inline uint32_t lerpIf(uint32_t a,uint32_t b,unsigned f) {
    return (f && a!=b)?interpolate(a,b,f):a;
}
static inline uint32_t rowInterpolate(const TmnxSampler *samp,unsigned y,const TmnxCoord *c){
    uint32_t a=getAt(samp,y+c->a);
    return (c->a==c->b||!c->f)?a:interpolate(a,getAt(samp,y+c->b),c->f);
}
typedef struct {int row;uint32_t p[1024];} TmnxCached;
static void fillCache(TmnxCached *dst,const TmnxSampler *sam,unsigned row,int n,const TmnxCoord *map){
    dst->row=(int)row;
    if(sam->decoded) {
        const uint32_t *p=sam->decoded+row;
        for(int i=0;i<n;i++){
            TmnxCoord c=map[i];uint32_t a=p[c.a];
            dst->p[i]=(c.a==c.b||!c.f)?a:interpolate(a,p[c.b],c.f);
        }
    } else if(sam->pal&&sam->tex->fmt==GPU_L8){
        const uint8_t*p=td_l8_row(sam->tex,false,row);
        for(int i=0;i<n;i++){
            TmnxCoord c=map[i];uint32_t a=sam->pal[td_i8(p,row,c.a)];
            dst->p[i]=(c.a==c.b||!c.f)?a:interpolate(a,sam->pal[td_i8(p,row,c.b)],c.f);
        }
    } else if(sam->tex->fmt==GPU_RGBA8) {
        const uint8_t *p=(const uint8_t*)sam->tex->data+row*4;
        for(int i=0;i<n;i++){
            TmnxCoord c=map[i];const uint8_t *a=p+c.a*4,*b=p+c.b*4;
            uint32_t k=rgba(a[3],a[2],a[1],a[0]);
            dst->p[i]=(c.a==c.b||!c.f)?k:interpolate(k,rgba(b[3],b[2],b[1],b[0]),c.f);
        }
    } else for(int i=0;i<n;i++)dst->p[i]=rowInterpolate(sam,row,map+i);
}
static bool alignedPaint(const Draw*d,const C3D_Tex*t,const uint32_t*decoded,const uint32_t*pal,uint32_t *color,uint32_t *z,int stride,
                  int xl,int xr,int yt,int yb,float originX,float originY,float ax,float bx,float ay,float by,
                  bool linear,bool normal,bool custom,unsigned weight,uint32_t vDepth,bool doTest,bool writeZ,bool writeC) {
    int n=xr-xl;
    if(n<1||n>1024||n*(yb-yt)<128)return false;
    bool flippedAtlas=(bx!=0||ay!=0);
    if(flippedAtlas&&(ax!=0||by!=0))return false;
    TmnxSampler sam={.tex=t,.decoded=decoded,.pal=pal};
    const uint32_t tint=d->tint.corners[0].color;
    const unsigned tintAlpha=tint>>24,alphaRef=(unsigned)s.aRef;
    const bool alpha=s.alpha;
    TmnxCoord xmap[1024];
    for(int x=xl;x<xr;x++){
        const float dx=x+0.5f-(d->left+d->cx);
        float u=(dx+d->cx)/d->w;
        TmnxCoord v=flippedAtlas?coordAt(originY+ay*u,t->height,linear):coordAt(originX+ax*u,t->width,linear);
        v.a=flippedAtlas?rowAt(&sam,v.a):colAt(&sam,v.a);
        v.b=flippedAtlas?rowAt(&sam,v.b):colAt(&sam,v.b);
        xmap[x-xl]=v;
    }
    TmnxCached cache[2]={{.row=-1},{.row=-1}};
    for(int y=yt;y<yb;y++){
        const float dy=y+0.5f-(d->top+d->cy);
        float v=(dy+d->cy)/d->h;
        TmnxCoord k=flippedAtlas?coordAt(originX+bx*v,t->width,linear):coordAt(originY+by*v,t->height,linear);
        k.a=flippedAtlas?colAt(&sam,k.a):rowAt(&sam,k.a);
        k.b=flippedAtlas?colAt(&sam,k.b):rowAt(&sam,k.b);
        const uint32_t *cachedA=NULL,*cachedB=NULL;
        if(!flippedAtlas&&linear) {
            TmnxCached *a=cache[0].row==(int)k.a?&cache[0]:&cache[1],*b=a==cache?cache+1:cache;
            if(a->row!=(int)k.a)fillCache(a,&sam,k.a,n,xmap);
            cachedA=a->p;
            if(!k.f||k.a==k.b)cachedB=cachedA;
            else {
                if(b->row!=(int)k.b)fillCache(b,&sam,k.b,n,xmap);
                cachedB=b->p;
            }
        }
        unsigned off=(unsigned)(y*stride+xl);
        for(int x=0;x<n;x++,off++){
            if(doTest&&!testValue(vDepth,z[off],s.zFunc))continue;
            uint32_t src;
            if(cachedA){
                uint32_t a=cachedA[x];
                src=(cachedA==cachedB)?a:lerpIf(a,cachedB[x],k.f);
            }else{
                const TmnxCoord q=xmap[x];
                if(!linear)src=getAt(&sam,q.a+k.a);
                else {
                    uint32_t a=rowInterpolate(&sam,q.a,&k);
                    src=(q.a==q.b||!q.f)?a:lerpIf(a,rowInterpolate(&sam,q.b,&k),q.f);
                }
            }
            if(custom||weight)src=shade(src,tint,(int)weight);
            else if(tintAlpha!=255)src=sourceModAlpha(src,tintAlpha);
            unsigned a=src>>24;
            if(alpha&&!testValue(a,alphaRef,s.aFunc))continue;
            if(writeZ)z[off]=vDepth;
            if(writeC){
                if(normal){if(a)color[off]=a==255?src:blendNormal(src,color[off]);}
                else color[off]=blendAdvanced(src,color[off]);
            }
        }
    }
    return true;
}

#ifdef TMNX_BINARY_PALETTE_EXPERIMENT
static inline bool isBinaryPalette(const uint32_t *pal){
    for(unsigned i=0;i<256;i++){
        unsigned a=pal[i]>>24;
        if(a&&a!=255)return false;
    }
    return true;
}
#endif

/* The normal nearest path pays coordinate clamping, format selection and
 * render-state dispatch per pixel in the reference. For larger rectangles,
 * resolve map and state once; use a format-specific inner loop. Same source
 * order and the exact old 16.16 increment, including its accumulated error. */
static inline uint32_t nearestRGBA8(const uint8_t*p){
    uint32_t x;memcpy(&x,p,4);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    x=__builtin_bswap32(x);
#endif
    return x;
}
#include "lane-kernels.inl"
#ifdef TMNX_A8_DEPTH_EXPERIMENT
typedef struct {uint16_t end,src;} A8Run;
typedef struct {uint16_t first,end;} A8Span;
static inline unsigned a8Row(const Draw*d,const C3D_Tex*t,int y,float originY,float by){
    unsigned sy=clampIndex((int)floorf(originY+((float)y+0.5f-d->top)*by/d->h),t->height);
    return tiledY(sy,t->width);
}
/* Collapse repeated samples of one depth-only image. This does NOT combine
 * two draws: any comparisons still see the exact current depth, and later
 * draws see the exact earlier writes. Do not infer coverage from an image
 * role, alpha being binary, neighboring masks, or its draw order. */
static bool a8DepthRows(const Draw*d,const C3D_Tex*t,uint32_t *z,int stride,int xl,int xr,int yt,int yb,
                        float originX,float originY,float ax,float by,unsigned va,unsigned alphaReq,
                        uint32_t vDepth,uint32_t zMax,bool useZ) {
    int n=xr-xl;
    if(n>1024||n<1||n*(yb-yt)<512||(fabsf(ax/d->w)>.75f&&fabsf(by/d->h)>.75f))return false;
    if(alphaReq>va)return true; /* max possible mul8(255,va) is va */
    unsigned lo=0,hi=255;
    if(va==255)lo=alphaReq;
    else while(lo<hi){
        unsigned mid=(lo+hi)/2;
        if(mul8(mid,va)>=alphaReq)hi=mid;else lo=mid+1;
    }
    A8Run runs[1024];
    int step=fixed(ax/d->w),tx=fixed(originX+((float)xl+0.5f-d->left)*ax/d->w);
    unsigned nr=0;
    for(int x=0;x<n;x++,tx+=step){
        unsigned src=tiledX(clampIndex(tx>>16,t->width));
        if(!nr||runs[nr-1].src!=src)runs[nr++]=(A8Run){.end=(uint16_t)(x+1),.src=(uint16_t)src};
        else runs[nr-1].end=(uint16_t)(x+1);
    }
    const uint8_t *data=t->data;
    A8Span spans[1024];
    for(int y=yt;y<yb;){
        unsigned row=a8Row(d,t,y,originY,by);
        int next=y+1;
        while(next<yb&&a8Row(d,t,next,originY,by)==row)next++;
        const uint8_t *src=data+row;
        unsigned nsp=0,start=0;
        for(unsigned run=0;run<nr;run++){
            unsigned end=runs[run].end;
            if(src[runs[run].src]>=lo){
                if(nsp&&spans[nsp-1].end==start)spans[nsp-1].end=(uint16_t)end;
                else spans[nsp++]=(A8Span){(uint16_t)start,(uint16_t)end};
            }
            start=end;
        }
        if(nsp){
#if defined(TMNX_DEPTH_LANES) && defined(TMNX_RASTER_LANES) && defined(__MMX__) && (defined(__i386__) || defined(__x86_64__))
            for(int gy=y;gy<next;gy++){
                uint32_t *out=z+gy*stride+xl;
                for(unsigned k=0;k<nsp;k++)laneDepthSpan(out+spans[k].first,spans[k].end-spans[k].first,zMax,vDepth,useZ);
            }
#else
            if(useZ)for(int gy=y;gy<next;gy++){
                uint32_t *out=z+gy*stride+xl;
                for(unsigned k=0;k<nsp;k++)for(unsigned x=spans[k].first;x<spans[k].end;x++)
                    if(out[x]<=zMax)out[x]=vDepth;
            }else for(int gy=y;gy<next;gy++){
                uint32_t *out=z+gy*stride+xl;
                for(unsigned k=0;k<nsp;k++)for(unsigned x=spans[k].first;x<spans[k].end;x++)out[x]=vDepth;
            }
#endif
        }
        y=next;
    }
    return true;
}
#endif
static bool nearestPaint(const Draw*d,const C3D_Tex*t,const uint32_t*decoded,const uint32_t*pal,uint32_t *color,uint32_t *z,int stride,
                         int xl,int xr,int yt,int yb,float originX,float originY,float ax,float by,float bx,float ay,
                         unsigned va,uint32_t vDepth,bool doTest,bool writeZ,bool writeC) {
    unsigned width=(unsigned)(xr-xl);
    if(width>1024||width*(unsigned)(yb-yt)<512||!writeZ)return false;
#ifdef TMNX_A8_DEPTH_EXPERIMENT
    const bool alphaDepth=t->fmt==GPU_A8&&!writeC;
#else
    const bool alphaDepth=false;
#endif
    if(!decoded&&!alphaDepth&&t->fmt!=GPU_RGBA8&&!(pal&&(t->fmt==GPU_L4||t->fmt==GPU_L8))&&t->fmt!=GPU_RGBA5551&&t->fmt!=GPU_RGB565)
        return false;
    if(s.alpha&&(s.aRef<0||s.aRef>255))return false;
    const unsigned alphaReq=s.alpha&&s.aFunc==GPU_GREATER?(unsigned)s.aRef+1:
        s.alpha&&s.aFunc==GPU_GEQUAL?(unsigned)s.aRef:0;
    if(alphaReq>255)return true;
    if(doTest&&s.zFunc==GPU_GREATER&&!vDepth)return true;
    const unsigned zMax=vDepth-(doTest&&s.zFunc==GPU_GREATER?1u:0u);
    const bool useZ=doTest&&(s.zFunc==GPU_GEQUAL||s.zFunc==GPU_GREATER);
    if(!writeC&&!alphaReq){
        for(int y=yt;y<yb;y++){
            uint32_t *row=z+y*stride+xl;
            if(!useZ)for(unsigned x=0;x<width;x++)row[x]=vDepth;
            else for(unsigned x=0;x<width;x++)if(row[x]<=zMax)row[x]=vDepth;
        }
        return true;
    }
    bool packed=bx!=0||ay!=0;
    if(packed&&(ax!=0||by!=0))return false;
#ifdef TMNX_A8_DEPTH_EXPERIMENT
    if(alphaDepth&&!packed&&a8DepthRows(d,t,z,stride,xl,xr,yt,yb,originX,originY,ax,by,va,alphaReq,vDepth,zMax,useZ))return true;
#endif
    unsigned xOff[1024];
    if(packed){
        for(unsigned i=0;i<width;i++){
            const float dx=(int)(i+xl)+0.5f-(d->left+d->cx);
            float u=(dx+d->cx)/d->w;
            unsigned sy=clampIndex(fixed(originY+ay*u)>>16,t->height);
            xOff[i]=decoded?sy*t->width:tiledY(sy,t->width);
        }
    }else{
        int step=fixed(ax/d->w),tx=fixed(originX+((float)xl+0.5f-d->left)*ax/d->w);
        for(unsigned i=0;i<width;i++,tx+=step) {
            unsigned sx=clampIndex(tx>>16,t->width);
            xOff[i]=decoded?sx:tiledX(sx);
        }
    }
#if defined(TMNX_RASTER_LANES) && defined(__MMX__) && (defined(__i386__) || defined(__x86_64__))
    if(!decoded&&t->fmt==GPU_L8&&pal&&va==255&&laneIndex(d,t,pal,color,z,stride,xl,yt,yb,width,xOff,packed,originX,originY,bx,by,vDepth,zMax,alphaReq,useZ,writeC))return true;
#endif
#ifdef TMNX_BINARY_PALETTE_EXPERIMENT
    /* This palette class allows a strictly bit-exact cutout instead of
       attempting the ordinary source-alpha blend for every visible pixel. */
    if(!decoded&&t->fmt==GPU_L8&&pal&&va==255&&width*(unsigned)(yb-yt)>=2048&&isBinaryPalette(pal)){
        const uint8_t *tile=t->data;
#define TMNX_CUTOUT(DOZ,REQ,WC) do { \
    for(int y=yt;y<yb;y++){ \
        unsigned row; \
        if(packed){ \
            const float dy=y+0.5f-(d->top+d->cy); \
            float v=(dy+d->cy)/d->h; \
            row=tiledX(clampIndex(fixed(originX+bx*v)>>16,t->width)); \
        }else { \
            float ty=originY+((float)y+0.5f-d->top)*by/d->h; \
            row=tiledY(ty<=0?0:ty>=t->height-1?t->height-1:(unsigned)ty,t->width); \
        } \
        const uint8_t *p=tile+row; \
        unsigned off=(unsigned)(y*stride+xl); \
        for(unsigned x=0;x<width;x++,off++){ \
            if(DOZ&&z[off]>zMax)continue; \
            uint32_t src=pal[p[xOff[x]]]; \
            bool opaque=(src&0x80000000u)!=0; \
            if(REQ&&!opaque)continue; \
            z[off]=vDepth; \
            if(WC&&opaque)color[off]=src; \
        } \
    } \
}while(0)
#define TMNX_CUT_MASK(DOZ,WC) do {if(alphaReq){TMNX_CUTOUT(DOZ,1,WC);}else{TMNX_CUTOUT(DOZ,0,WC);}}while(0)
        if(writeC){
            if(useZ){TMNX_CUT_MASK(1,1);}else{TMNX_CUT_MASK(0,1);}
        }else{
            if(useZ){TMNX_CUT_MASK(1,0);}else{TMNX_CUT_MASK(0,0);}
        }
#undef TMNX_CUT_MASK
#undef TMNX_CUTOUT
        return true;
    }
#endif
    uint32_t mod[256];
    if(pal&&va!=255){
        unsigned cols=t->fmt==GPU_L4?16u:256u;
        for(unsigned i=0;i<cols;i++)mod[i]=sourceModAlpha(pal[i],va);
        pal=mod;
    }
    const uint8_t *data=t->data;
#define TMNX_ROW(TYO,PIXEL,DOZ,MODA,WC) do { \
    for(int y=yt;y<yb;y++){ \
        unsigned row; \
        if(packed){ \
            const float dy=y+0.5f-(d->top+d->cy); \
            float v=(dy+d->cy)/d->h; \
            unsigned sx=clampIndex(fixed(originX+bx*v)>>16,t->width); \
            row=decoded?sx:tiledX(sx); \
        }else{ \
            unsigned sy=clampIndex((int)floorf(originY+((float)y+0.5f-d->top)*by/d->h),t->height); \
            row=(TYO); \
        } \
        const uint8_t *td_l8=(t->fmt==GPU_L8?td_l8_row(t,packed,row):NULL); \
        unsigned off=(unsigned)(y*stride+xl); \
        for(unsigned x=0;x<width;x++,off++){ \
            if(DOZ&&z[off]>zMax)continue; \
            unsigned at=row+xOff[x]; \
            uint32_t src=(PIXEL); \
            if(MODA)src=sourceModAlpha(src,va); \
            const unsigned a=src>>24; \
            if(a<alphaReq)continue; \
            z[off]=vDepth; \
            if(WC&&a)color[off]=a==255?src:blendNormal(src,color[off]); \
        } \
    } \
}while(0)
#define TMNX_STATES(TYO,PIXEL,CANMOD,WC) do { \
    if(useZ){ \
        if(CANMOD&&va!=255){TMNX_ROW(TYO,PIXEL,1,1,WC);}else {TMNX_ROW(TYO,PIXEL,1,0,WC);} \
    }else { \
        if(CANMOD&&va!=255){TMNX_ROW(TYO,PIXEL,0,1,WC);}else {TMNX_ROW(TYO,PIXEL,0,0,WC);} \
    } \
}while(0)
#define TMNX_FORMAT(TYO,PIXEL,CANMOD) do { \
    if(writeC){TMNX_STATES(TYO,PIXEL,CANMOD,1);}else {TMNX_STATES(TYO,PIXEL,CANMOD,0);} \
}while(0)
    if(decoded){TMNX_FORMAT(sy*t->width,decoded[at],1);}
    else if(t->fmt==GPU_RGBA8){TMNX_FORMAT(tiledY(sy,t->width),nearestRGBA8(data+at*4),1);}
    else if(alphaDepth){TMNX_FORMAT(tiledY(sy,t->width),(uint32_t)data[at]<<24,1);}
    else if(t->fmt==GPU_L8){TMNX_FORMAT(tiledY(sy,t->width),pal[td_i8(td_l8,row,xOff[x])],0);}
    else if(t->fmt==GPU_L4){TMNX_FORMAT(tiledY(sy,t->width),pal[(data[at>>1]>>((at&1u)*4))&15u],0);}
    else if(t->fmt==GPU_RGBA5551){TMNX_FORMAT(tiledY(sy,t->width),textureColor(data,GPU_RGBA5551,at,NULL),1);}
    else {TMNX_FORMAT(tiledY(sy,t->width),textureColor(data,GPU_RGB565,at,NULL),1);}
#undef TMNX_FORMAT
#undef TMNX_STATES
#undef TMNX_ROW
    return true;
}

/* Compile this combinator pattern, not an asset or a menu. RGB is a fixed
 * operand, A is saturating subtraction of primary A from sampled A. Every
 * condition below is part of the baseline combiner semantics. */
static inline bool thresholdProgram(void){
    const C3D_TexEnv *e=s.env+4,*last=e+1;
    return e->rgbFunc==GPU_REPLACE&&e->alphaFunc==GPU_SUBTRACT&&
           e->rgb[0]==GPU_CONSTANT&&e->rgbOp[0]!=GPU_TEVOP_RGB_SRC_ALPHA&&
           e->alpha[0]==GPU_TEXTURE0&&e->alpha[1]==GPU_PRIMARY_COLOR&&
           !last->rgbFunc&&!last->alphaFunc;
}
static inline uint32_t blendFixedConstant(uint32_t src,uint32_t dst,unsigned a){
    if(!a)return dst;
    if(a==255)return src;
    uint32_t lo=(src&0x00ff00ffu)*a+(dst&0x00ff00ffu)*(255-a)+0x00800080u;
    uint32_t hi=((src>>8)&0x00ff00ffu)*a+((dst>>8)&0x00ff00ffu)*(255-a)+0x00800080u;
    lo+=(lo>>8)&0x00ff00ffu;
    hi+=(hi>>8)&0x00ff00ffu;
    return ((lo>>8)&0x00ff00ffu)|(hi&0xff00ff00u);
}
static bool thresholdPaint(const Draw*d,const C3D_Tex*t,uint32_t *color,uint32_t *z,int stride,int xl,int xr,int yt,int yb,
                           float originX,float originY,float ax,float bx,float ay,float by,uint32_t vDepth,bool doTest,bool writeZ,bool writeC){
    const bool a8=t->fmt==GPU_A8;
    bool packed=bx!=0||ay!=0;
    if((!a8&&t->fmt!=GPU_RGBA4)||(packed&&(ax!=0||by!=0)))return false;
    if(s.alpha&&(s.aRef<0||s.aRef>255))return false;
    bool normal=stateDefault()!=0;
    const bool constant=s.srcRgb==GPU_CONSTANT_ALPHA&&s.dstRgb==GPU_ONE_MINUS_CONSTANT_ALPHA&&
                        s.srcA==GPU_CONSTANT_ALPHA&&s.dstA==GPU_ONE_MINUS_CONSTANT_ALPHA;
    unsigned width=(unsigned)(xr-xl);
    if(width>1024||!(normal||constant)||!thresholdProgram())return false;
    const unsigned alphaReq=s.alpha&&s.aFunc==GPU_GREATER?(unsigned)s.aRef+1:
        s.alpha&&s.aFunc==GPU_GEQUAL?(unsigned)s.aRef:0;
    if(alphaReq>255)return true;
    if(doTest&&s.zFunc==GPU_GREATER&&!vDepth)return true;
    const unsigned zMax=vDepth-(doTest&&s.zFunc==GPU_GREATER?1u:0u);
    const bool useZ=doTest&&(s.zFunc==GPU_GEQUAL||s.zFunc==GPU_GREATER);
    unsigned threshold=d->tint.corners[0].color>>24,minRaw=alphaReq?threshold+alphaReq:0;
    if(minRaw>255)return true;
    unsigned xOff[1024];
    for(unsigned i=0;i<width;i++){
        const float dx=(int)(i+(unsigned)xl)+0.5f-(d->left+d->cx);
        float u=(dx+d->cx)/d->w;
        unsigned first=packed?tiledY(clampIndex(fixed(originY+ay*u)>>16,t->height),t->width):
            tiledX(clampIndex(fixed(originX+ax*u)>>16,t->width));
        xOff[i]=a8?first:first*2;
    }
    uint32_t rgb=s.env[4].color&0xffffffu;
    const unsigned bf=s.blend>>24;
    const uint8_t *p=t->data;
#define TMNX_THRES(DOZ,AS_A8,USE_FIXED) do { \
    for(int y=yt;y<yb;y++){ \
        const float dy=y+0.5f-(d->top+d->cy); \
        float v=(dy+d->cy)/d->h; \
        unsigned row=packed?tiledX(clampIndex(fixed(originX+bx*v)>>16,t->width)): \
            tiledY(clampIndex(fixed(originY+by*v)>>16,t->height),t->width); \
        const uint8_t *data=p+(AS_A8?row:row*2); \
        const unsigned off=(unsigned)(y*stride+xl); \
        for(unsigned x=0;x<width;x++){ \
            if(DOZ&&z[off+x]>zMax)continue; \
            const unsigned px=data[xOff[x]]; \
            const unsigned raw=AS_A8?px:expand4(px&15u); \
            if(raw<minRaw)continue; \
            uint32_t src=rgb|(combine(GPU_SUBTRACT,raw,threshold)<<24); \
            if(writeZ)z[off+x]=vDepth; \
            if(writeC){ \
               if(USE_FIXED){if(bf)color[off+x]=blendFixedConstant(src,color[off+x],bf);} \
               else if(src>>24)color[off+x]=(src>>24)==255?src:blendNormal(src,color[off+x]); \
            } \
        } \
    } \
}while(0)
#define TMNX_THRES_FMT(AS_A8,FIXED) do { \
    if(useZ){TMNX_THRES(1,AS_A8,FIXED);}else{TMNX_THRES(0,AS_A8,FIXED);} \
}while(0)
    if(a8){if(constant){TMNX_THRES_FMT(1,1);}else{TMNX_THRES_FMT(1,0);}}
    else{if(constant){TMNX_THRES_FMT(0,1);}else{TMNX_THRES_FMT(0,0);}}
#undef TMNX_THRES_FMT
#undef TMNX_THRES
    return true;
}

/* Two identical solid pixels per Pentium III MMX register. The quotient uses
 * the renderer's exact byte rounding, not the GPU/destination's approximate
 * blending. Never change rectangle coverage or any side/depth effect. */
#if defined(__MMX__) && (defined(__i386__) || defined(__x86_64__))
#include <mmintrin.h>
static inline __m64 read2(const uint32_t *p){
    __m64 v;memcpy(&v,p,sizeof v);return v;
}
static inline void write2(uint32_t *dst,__m64 v){memcpy(dst,&v,sizeof v);}
static inline __m64 div255Words(__m64 v){return _mm_srli_pi16(_mm_add_pi16(v,_mm_srli_pi16(v,8)),8);}
static inline __m64 blend2(__m64 dst,__m64 pre,__m64 factor,__m64 zero){
    __m64 lo=_mm_add_pi16(pre,_mm_mullo_pi16(_mm_unpacklo_pi8(dst,zero),factor));
    __m64 hi=_mm_add_pi16(pre,_mm_mullo_pi16(_mm_unpackhi_pi8(dst,zero),factor));
    return _mm_packs_pu16(div255Words(lo),div255Words(hi));
}
#endif
static bool solidPaint(uint32_t *color,uint32_t *z,int stride,int xl,int xr,int yt,int yb,
                        uint32_t vDepth,uint32_t rgba,bool doTest,bool writeZ,bool writeC){
#if defined(__MMX__) && (defined(__i386__) || defined(__x86_64__))
    const int n=xr-xl;
    if(n*(yb-yt)<192||!writeC)return false;
    if(doTest&&s.zFunc==GPU_GREATER&&!vDepth)return true;
    const unsigned zMax=vDepth-(doTest&&s.zFunc==GPU_GREATER?1u:0u);
    const bool useZ=doTest&&(s.zFunc==GPU_GEQUAL||s.zFunc==GPU_GREATER);
    const unsigned a=rgba>>24;
    if(!a&&!writeZ)return true;
    __m64 zz=_mm_set1_pi32((int)vDepth),lim=_mm_set1_pi32((int)zMax);
    __m64 fill=_mm_set1_pi32((int)rgba);
    __m64 zero=_mm_setzero_si64(), factor=_mm_set1_pi16((short)(255-a));
    __m64 pre=_mm_add_pi16(_mm_mullo_pi16(_mm_unpacklo_pi8(fill,zero),_mm_set1_pi16((short)a)),_mm_set1_pi16(128));
    for(int y=yt;y<yb;y++){
        uint32_t *c=color+y*stride+xl,*dp=writeZ||useZ?z+y*stride+xl:NULL;
        int x=0;
        if(!useZ){
            if(writeZ)for(;x+1<n;x+=2)write2(dp+x,zz);
            if(writeZ&&x<n)dp[x]=vDepth;
            x=0;
            if(a==255){for(;x+1<n;x+=2)write2(c+x,fill);}
            else if(a){for(;x+1<n;x+=2)write2(c+x,blend2(read2(c+x),pre,factor,zero));}
            else continue;
            for(;x<n;x++)c[x]=blendNormal(rgba,c[x]);
        }else {
            for(;x+1<n;x+=2){
                __m64 fail=_mm_cmpgt_pi32(read2(dp+x),lim);
                uint32_t fail2[2];memcpy(fail2,&fail,8);
                if(!fail2[0]&&!fail2[1]){
                    if(writeZ)write2(dp+x,zz);
                    if(a)write2(c+x,a==255?fill:blend2(read2(c+x),pre,factor,zero));
                }else{
                    if(!fail2[0]){
                        if(writeZ)dp[x]=vDepth;
                        if(a)c[x]=blendNormal(rgba,c[x]);
                    }
                    if(!fail2[1]){
                        if(writeZ)dp[x+1]=vDepth;
                        if(a)c[x+1]=blendNormal(rgba,c[x+1]);
                    }
                }
            }
            if(x<n&&dp[x]<=zMax){
                if(writeZ)dp[x]=vDepth;
                if(a)c[x]=blendNormal(rgba,c[x]);
            }
        }
    }
    _mm_empty(); /* On stock Xbox this restores x87/MMX shared register state. */
    return true;
#else
    (void)color;(void)z;(void)stride;(void)xl;(void)xr;(void)yt;(void)yb;
    (void)vDepth;(void)rgba;(void)doTest;(void)writeZ;(void)writeC;
    return false;
#endif
}
