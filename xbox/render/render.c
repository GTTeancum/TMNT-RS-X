/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "texel.h"
#include "sample.h"
#include "indexed-bands.h"
#include "rows.h"
#include "pixel-math.h"
#include "raster-mmx.h"
#ifdef TMNX_FRAME_TRACE
#include "tmnx-frame-trace.h"
#endif
#include "data.h"
#include "pal.h"
#ifdef TMNX_TILE_DEPTH
#include "depth-ranges.h"
#endif
#include <math.h>
#ifdef TMNX_STAGE_COLOR_CACHE
#include <stdlib.h>
#endif
#include <string.h>
#include <stdarg.h>

/* Render at the 3DS game's logical resolution, not at dashboard/output
   resolution. Texture source remains compact and swizzled so a level does not
   inflate three sheets' worth of memory just to colorize alternate palettes. */
#define MAX_BATCH 96
#define MAX_SCREEN_W 400
#define MAX_SCREEN_H 240
#define Z_SHIFT 16777215.0f
typedef struct {
    C3D_Tex *texture;
    Tex3DS_SubTexture uv;
    C2D_ImageTint tint;
    float left,top,w,h,angle,cx,cy,z;
    uint32_t color;
    bool flipX,flipY;
} Draw;
typedef struct {
    bool depth,alpha;
    int zFunc,zMask,aFunc,aRef;
    int srcRgb,dstRgb,srcA,dstA;
    uint32_t blend;
    C3D_TexEnv env[6];
    int tint;
} State;
static State s;
static Draw queue[MAX_BATCH];
static unsigned queued;
static C3D_RenderTarget *target,*top,*bottom;
#ifdef TMNX_TILE_DEPTH
static TmnxDepthRanges tileDepth;
#endif
static uint32_t palette[256];
static bool paletteBinary;
static const uint8_t *palKey;
static unsigned palSize;
static bool palArmed;
static const C3D_Tex *palTex;
static TmnxPresent present;
static void *presentUser;
static uint32_t *etc;
static size_t etcCapacity,framebufferBytes;
static const C3D_Tex *etcKey;
static const void *etcBytes;
static uint32_t etcEpoch;
#ifdef TMNX_RENDER_TEST_COUNTERS
static unsigned etcDecodeCount;
unsigned tmnxTestETCDecodes(void){return etcDecodeCount;}
#endif
static bool topDirty,active;
static uint8_t topReadback[MAX_SCREEN_W*MAX_SCREEN_H*3];
static uint16_t bottomReadback[320*240];
static uint64_t frameStart,rasterTicks;
static float processMs,rasterMs;
extern size_t tmnxTextureAllocated(void);
extern void __wrap_C3D_FrameEnd(uint8_t);
#ifdef TMNX_STAGE_COLOR_CACHE
static inline size_t stageColorBytes(void);
#endif

void tmnxRenderSetPresenter(TmnxPresent fn,void *user){present=fn;presentUser=user;}
size_t tmnxRenderAllocated(void){
    return framebufferBytes+sizeof(topReadback)+sizeof(bottomReadback)+etcCapacity*sizeof(*etc)
#ifdef TMNX_TILE_DEPTH
        +sizeof(tileDepth)
#endif
#ifdef TMNX_STAGE_COLOR_CACHE
        +stageColorBytes()
#endif
        +sizeof(queue)+sizeof(palette)+tmnxTextureAllocated();
}
static unsigned stateDefault(void) {
    return (unsigned)(s.srcRgb==GPU_SRC_ALPHA&&s.dstRgb==GPU_ONE_MINUS_SRC_ALPHA&&s.srcA==GPU_SRC_ALPHA&&s.dstA==GPU_ONE_MINUS_SRC_ALPHA);
}
static unsigned factor(int which,unsigned alpha){
    switch(which){
        case GPU_ONE:return 255;
        case GPU_SRC_ALPHA:return alpha;
        case GPU_ONE_MINUS_SRC_ALPHA:return 255-alpha;
        case GPU_CONSTANT_ALPHA:return s.blend>>24;
        case GPU_ONE_MINUS_CONSTANT_ALPHA:return 255-(s.blend>>24);
        default:return 0;
    }
}
static unsigned mix(unsigned src,unsigned dst,unsigned sf,unsigned df) {
    unsigned v=src*sf+dst*df+128;
    v=(v+(v>>8))>>8;return v>255?255:v;
}
static uint32_t blendAdvanced(uint32_t src,uint32_t dst) {
    unsigned a=src>>24;
    unsigned sf=factor(s.srcRgb,a),df=factor(s.dstRgb,a),sa=factor(s.srcA,a),da=factor(s.dstA,a);
    return rgba(mix(ch(src,0),ch(dst,0),sf,df),mix(ch(src,1),ch(dst,1),sf,df),mix(ch(src,2),ch(dst,2),sf,df),mix(a,dst>>24,sa,da));
}
static bool testValue(unsigned a,unsigned b,int fn) {
    if(fn==GPU_GEQUAL)return a>=b;
    if(fn==GPU_GREATER)return a>b;
    return true;
}
static uint32_t sampleNearest(const C3D_Tex*t,unsigned x,unsigned y,const uint32_t*pal,const uint32_t*decoded) {
    if(decoded)return decoded[y*t->width+x];
    return td_color(t->data,t->fmt,tiledY(y,t->width)+tiledX(x),pal);
}
static unsigned clampIndex(int i,unsigned lim){return i<0?0:(unsigned)i>=lim?lim-1:(unsigned)i;}
static uint32_t interpolate(uint32_t a,uint32_t b,unsigned w) {
    unsigned p=256-w;
    uint32_t ag=(a&0x00ff00ffu)*p+(b&0x00ff00ffu)*w+0x00800080u;
    uint32_t rb=((a>>8)&0x00ff00ffu)*p+((b>>8)&0x00ff00ffu)*w+0x00800080u;
    return ((ag>>8)&0x00ff00ffu)|(rb&0xff00ff00u);
}
static uint32_t sampleLinear(const C3D_Tex*t,int x,int y,const uint32_t*pal,const uint32_t*decoded) {
    x-=32768;y-=32768;
    int sx=x>>16,sy=y>>16;
    unsigned fx=(x>>8)&255,fy=(y>>8)&255;
    unsigned x0=clampIndex(sx,t->width),x1=clampIndex(sx+1,t->width),y0=clampIndex(sy,t->height),y1=clampIndex(sy+1,t->height);
    uint32_t a=interpolate(sampleNearest(t,x0,y0,pal,decoded),sampleNearest(t,x1,y0,pal,decoded),fx);
    uint32_t b=interpolate(sampleNearest(t,x0,y1,pal,decoded),sampleNearest(t,x1,y1,pal,decoded),fx);
    return interpolate(a,b,fy);
}
static unsigned fromEnv(int source,int op,int channel,uint32_t prev,uint32_t texture,uint32_t vertex,uint32_t color) {
    uint32_t val;
    switch(source){
        case GPU_TEXTURE0:val=texture;break;
        case GPU_PRIMARY_COLOR:val=vertex;break;
        case GPU_CONSTANT:val=color;break;
        default:val=prev;break;
    }
    return ch(val,op==GPU_TEVOP_RGB_SRC_ALPHA?3:channel);
}
static unsigned combine(int func,unsigned a,unsigned b){
    switch(func){
        case GPU_MODULATE:return mul8(a,b);
        case GPU_ADD:return a+b>255?255:a+b;
        case GPU_SUBTRACT:return a>b?a-b:0;
        default:return a;
    }
}
static uint32_t shade(uint32_t texture,uint32_t color,int weight){
    unsigned a=mul8(texture>>24,color>>24);
    uint32_t prev=(texture&0x00ffffffu)|(a<<24);
    if(weight){
        unsigned f[3],luma=(77*ch(texture,0)+150*ch(texture,1)+29*ch(texture,2)+128)>>8;
        for(int i=0;i<3;i++){
            unsigned raw=ch(texture,i),tint=ch(color,i),out=tint;
            switch(s.tint){
            case C2D_TintMult:out=mul8(raw,tint);break;
            case C2D_TintLuma:out=s.env[2].rgbFunc==GPU_ADD?combine(GPU_ADD,luma,tint):mul8(luma,tint);break;
            default:break;
            }
            f[i]=mix(out,raw,(unsigned)weight,255u-(unsigned)weight);
        }
        prev=rgba(f[0],f[1],f[2],a);
    }
    for(int i=4;i<=5;i++){
        const C3D_TexEnv*e=s.env+i;
        unsigned o[4];
        if(!(e->rgbFunc|e->alphaFunc))continue;
        for(int c=0;c<3;c++)
            o[c]=combine(e->rgbFunc,fromEnv(e->rgb[0],e->rgbOp[0],c,prev,texture,color,e->color),fromEnv(e->rgb[1],e->rgbOp[1],c,prev,texture,color,e->color));
        o[3]=combine(e->alphaFunc,fromEnv(e->alpha[0],e->alphaOp[0],3,prev,texture,color,e->color),fromEnv(e->alpha[1],e->alphaOp[1],3,prev,texture,color,e->color));
        prev=rgba(o[0],o[1],o[2],o[3]);
    }
    return prev;
}
static uint32_t depthValue(float z) {
    return z<=0?0u:z>=1?0xffffffu:(unsigned)(z*Z_SHIFT+0.5f);
}
static uint32_t lerpTint(const C2D_ImageTint*t,float x,float y,unsigned *weight){
    unsigned a[4];float b[4];
    /* citro2d's two quad triangles share the TR/BL diagonal. */
    if(x+y<=1){b[0]=1-x-y;b[1]=x;b[2]=y;b[3]=0;}
    else {b[0]=0;b[1]=1-y;b[2]=1-x;b[3]=x+y-1;}
    for(int k=0;k<4;k++){
        float v=0;
        for(int i=0;i<4;i++)v+=b[i]*ch(t->corners[i].color,k);
        a[k]=sat((int)(v+0.5f));
    }
    float w=0;for(int i=0;i<4;i++)w+=b[i]*t->corners[i].blend;
    *weight=sat((int)(255*w+0.5f));return rgba(a[0],a[1],a[2],a[3]);
}
static bool allSolid(const C2D_ImageTint*t){
    return t->corners[0].color==t->corners[1].color&&t->corners[0].color==t->corners[2].color&&
        t->corners[0].color==t->corners[3].color&&t->corners[0].blend==t->corners[1].blend&&
        t->corners[0].blend==t->corners[2].blend&&t->corners[0].blend==t->corners[3].blend;
}
static int clipFrom(float p,int end) {
    /* p is finite and end is validated. For the remaining nonnegative
       interval, truncation plus the fraction bit is ceil(p - 0.5).
       Avoid the SDK's x87 ceilf here even with separate integer kernels. */
    if(!(p>0.5f)) return 0;
    if(p>(float)end+0.5f)return end;
    const float q=p-0.5f;
    const int i=(int)q;
    return i+(q>(float)i);
}
static int fixed(float x) {
    if(x>8192.f)x=8192.f;else if(x<-8192.f)x=-8192.f;
    return (int)(x*65536.f);
}
static void bounds(const Draw*d,float c,float q,float *x0,float*y0,float*x1,float*y1) {
    if(d->angle==0){
        *x0=d->left;*x1=d->left+d->w;*y0=d->top;*y1=d->top+d->h;return;
    }
    *x0=*y0=1e8f;*x1=*y1=-1e8f;
    for(int i=0;i<4;i++){
        float x=(i&1?d->w:0)-d->cx,y=(i&2?d->h:0)-d->cy;
        float dx=d->left+d->cx+x*c-y*q,dy=d->top+d->cy+x*q+y*c;
        *x0=fminf(*x0,dx);*x1=fmaxf(*x1,dx);*y0=fminf(*y0,dy);*y1=fmaxf(*y1,dy);
    }
}
/* Region packed at its own pitch, retaining the same texture-generation key. */
static unsigned etcX,etcY,etcW,etcH;
/* The decoded scratch has one owner. Delete is reached after the original
   drawing/decode fence, never to an active in-flight bitmap. */
void tmnxRenderForgetETC(const C3D_Tex*t){
    if(t&&t==etcKey){
        free(etc); etc=NULL; etcCapacity=0; etcKey=NULL; etcBytes=NULL;
        etcX=etcY=etcW=etcH=0;
    }
}
extern bool tmnxDecodeETCRegion(const C3D_Tex*,unsigned,unsigned,unsigned,unsigned,uint32_t*);
static bool setupETCWindow(const C3D_Tex*t,unsigned x,unsigned y,unsigned w,unsigned h){
    uint32_t epoch=tmnxTextureEpoch();
    if(etcKey==t&&etcBytes==t->data&&etcEpoch==epoch&&etcW&&etcH&&
       x>=etcX&&y>=etcY&&x+w<=etcX+etcW&&y+h<=etcY+etcH)
        return true;
    unsigned need=w*h;
    if(need>etcCapacity){
        uint32_t *p=realloc(etc,need*sizeof(*p));
        if(!p)return false;
        etc=p;etcCapacity=need;
    }
    if(!tmnxDecodeETCRegion(t,x,y,w,h,etc))return false;
    etcX=x;etcY=y;etcW=w;etcH=h;etcKey=t;etcBytes=t->data;etcEpoch=epoch;
#ifdef TMNX_RENDER_TEST_COUNTERS
    etcDecodeCount++;
#endif
    return true;
}
static bool setupETC(const C3D_Tex*t) {
    uint32_t epoch=tmnxTextureEpoch();
    if(etcKey==t && etcBytes==t->data && etcEpoch==epoch && !etcX && !etcY && etcW==t->width && etcH==t->height)return true;
    unsigned n=t->width*t->height;
    if(n>etcCapacity){
        uint32_t *p=realloc(etc,n*sizeof(*p));
        if(!p)return false;
        etc=p;etcCapacity=n;
    }
    tmnxDecodeETC(t,etc);etcKey=t;etcBytes=t->data;etcEpoch=epoch;
    etcX=etcY=0;etcW=t->width;etcH=t->height;
#ifdef TMNX_RENDER_TEST_COUNTERS
    etcDecodeCount++;
#endif
    return true;
}
#include "target-depth.inl"
#ifdef TMNX_STAGE_COLOR_CACHE
#if !defined(TMNX_TILE_DEPTH) || !defined(TMNX_TD_TARGET) || defined(TMNX_TD_ROWS) || defined(TMNX_LEGACY_INDEXED_SAMPLING)
#error "stage color cache needs the owned tile depth plus original cooked resident indexed renderer"
#endif
#include "stage-color-cache.inl"
#endif
#include "scanline.inl"
static void paintDraw(const Draw*d
#ifdef TMNX_TILE_DEPTH
                      ,PaintDepth *depthWork
#endif
) {
    if(!target||!(d->w>0)||!(d->h>0)||!isfinite(d->w)||!isfinite(d->h)||
       !isfinite(d->left)||!isfinite(d->top)||!isfinite(d->angle)||
       !isfinite(d->cx)||!isfinite(d->cy)||!isfinite(d->z))return;
    const C3D_Tex*t=d->texture;td_use(t);
    if(t&&!t->data)return;
    bool rotated=d->angle!=0;
    float c=rotated?cosf(d->angle):1,q=rotated?sinf(d->angle):0;
    float x0,y0,x1,y1;
    bounds(d,c,q,&x0,&y0,&x1,&y1);
    const int stride=target->logicalW,hgt=target->logicalH;
    if(stride<1||stride>1024||hgt<1||hgt>1024||
       !isfinite(x0)||!isfinite(x1)||!isfinite(y0)||!isfinite(y1))return;
    const int xl=clipFrom(x0,stride),xr=clipFrom(x1,stride),yt=clipFrom(y0,hgt),yb=clipFrom(y1,hgt);
    if(xl<0||yt<0||xr>stride||yb>hgt||xl>=xr||yt>=yb)return;
    if(target==top)topDirty=true;
    const uint32_t *decoded=NULL,*pal=NULL;
    if(t){
        if(palKey&&(t->fmt==GPU_L4||t->fmt==GPU_L8))pal=palette;
    }
    bool normal=stateDefault(),all=allSolid(&d->tint);
    bool doTest=s.depth&&target->depth&&s.zFunc!=GPU_ALWAYS,writeZ=target->depth&&(s.zMask&GPU_WRITE_DEPTH);
    bool writeC=(s.zMask&GPU_WRITE_COLOR)!=0;
    uint32_t vDepth=depthValue(d->z);
#ifdef TMNX_BOUND_REPORT
    const bool originalTest=doTest;
#endif
    doTest=boundCheck(target,vDepth,writeZ,doTest);
    /* Keep the pre-tile eligibility for ETC's direct-copy sampling path.
       The new bounds may remove comparisons, not select different sampling. */
    const bool etcDirectDepth=!doTest;
#ifdef TMNX_TILE_DEPTH
    const unsigned tileFlags=tileDepthBegin(depthWork,target,
        (TmnxZRect){(unsigned)xl,(unsigned)yt,(unsigned)xr,(unsigned)yb},vDepth,doTest,writeZ);
    if(tileFlags&TMNX_ZREJECT){depthWork->handled=true;return;}
    doTest=(tileFlags&TMNX_ZTEST)!=0;
    /* Generic loops keep their original write and sampling options.
       Only exact store-eliding paths may clear the original write bit. */
#endif
#ifdef TMNX_BOUND_REPORT
    if(originalTest&&!doTest)boundObserve(t?(unsigned)t->fmt:14u,(unsigned)((xr-xl)*(yb-yt)));
#endif
    const unsigned va=d->tint.corners[0].color>>24;
    const unsigned weight=sat((int)(255*d->tint.corners[0].blend+0.5f));
    bool custom=(s.env[4].rgbFunc|s.env[4].alphaFunc|s.env[5].rgbFunc|s.env[5].alphaFunc)!=0;
    bool basic=normal&&!custom&&(!t||(all&&va==255&&!weight));
    uint32_t *color=target->frameBuf.colorBuf,*z=(uint32_t*)target->depth;
    float ax=0,bx=0,ay=0,by=0,originX=0,originY=0;
    if(t){
        /* Citro3D stores v=1 at the upper row. A rotated atlas entry is
           indicated by top<bottom, not by a screen-space mirroring scale. */
        if(d->uv.top>=d->uv.bottom){
            ax=(d->uv.right-d->uv.left)*t->width;
            by=(d->uv.top-d->uv.bottom)*t->height;
            originX=d->uv.left*t->width; originY=(1-d->uv.top)*t->height;
        }else {
            bx=(d->uv.bottom-d->uv.top)*t->width;
            ay=(d->uv.left-d->uv.right)*t->height;
            originX=d->uv.top*t->width; originY=(1-d->uv.left)*t->height;
        }
    }
    if(d->flipX){originX+=ax;originY+=ay;ax=-ax;ay=-ay;}
    if(d->flipY){originX+=bx;originY+=by;bx=-bx;by=-by;}
    /* Rect/fade hot path avoids transforming or sampling each pixel. */
    if(!t&&all&&!rotated){
        unsigned a=d->color>>24;
        if(s.alpha&&!testValue(a,(unsigned)s.aRef,s.aFunc)){
#ifdef TMNX_TILE_DEPTH
            depthWork->handled=true;
#endif
            return;
        }
#ifdef TMNX_TILE_DEPTH
        if(depthWork->ranges){
            if(!(tileFlags&TMNX_ZWRITE))writeZ=depthWork->mayWrite=false;
            depthWork->full=writeZ&&!doTest;
        }
#endif
        if(normal&&solidPaint(color,z,stride,xl,xr,yt,yb,vDepth,d->color,doTest,writeZ,writeC))return;
        if(!doTest&&normal&&writeC&&a==255){
            for(int y=yt;y<yb;y++){
                uint32_t *line=color+y*stride;
                for(int x=xl;x<xr;x++)line[x]=d->color;
            }
            if(writeZ)for(int y=yt;y<yb;y++){
                uint32_t *line=z+y*stride;
                for(int x=xl;x<xr;x++)line[x]=vDepth;
            }
            return;
        }
        for(int y=yt;y<yb;y++){
            unsigned off=(unsigned)(y*stride+xl);
            for(int x=xl;x<xr;x++,off++){
                if(doTest&&!testValue(vDepth,z[off],s.zFunc))continue;
                if(writeZ)z[off]=vDepth;
                if(writeC)color[off]=normal?blendNormal(d->color,color[off]):blendAdvanced(d->color,color[off]);
            }
        }
        return;
    }
    /* The intro video is ETC1 and sets linear filtering, but its normal
       placement samples texel centers at a 1:1 scale. Exact rows can be
       copied directly after decoding; overlays still blend over them. */
    if(t&&t->fmt==GPU_ETC1&&normal&&!custom&&all&&!weight&&va==255&&
        !rotated&&ax==d->w&&by==d->h&&bx==0&&ay==0&&etcDirectDepth&&writeC){
        float fx=originX+(float)xl-d->left,fy=originY+(float)yt-d->top;
        if(fx==floorf(fx)&&fy==floorf(fy)&&fx>=0&&fy>=0&&fx+xr-xl<=t->width&&fy+yb-yt<=t->height){
            unsigned ox=(unsigned)fx&~7u,oy=(unsigned)fy&~7u;
            unsigned endx=((unsigned)fx+(unsigned)(xr-xl)+7u)&~7u;
            unsigned endy=((unsigned)fy+(unsigned)(yb-yt)+7u)&~7u;
            if(setupETCWindow(t,ox,oy,endx-ox,endy-oy)){
#ifdef TMNX_TILE_DEPTH
                if(depthWork->ranges)depthWork->full=writeZ;
#endif
                const uint32_t *row=etc+((unsigned)fy-etcY)*etcW+(unsigned)fx-etcX;
                for(int y=yt;y<yb;y++,row+=etcW){
                    memcpy(color+y*stride+xl,row,(unsigned)(xr-xl)*sizeof(*row));
                    if(writeZ)for(int x=xl;x<xr;x++)z[y*stride+x]=vDepth;
                }
                return;
            }
            // Unsupported or allocation failure leaves original complete fallback.

        }
    }
    if(t&&(t->fmt==GPU_ETC1||t->fmt==GPU_ETC1A4)){
        if(!setupETC(t))return;
        decoded=etc;
    }
    bool linear=t&&t->filter==GPU_LINEAR;
    if(linear&&!rotated&&bx==0&&ay==0&&fabsf(ax)==d->w&&fabsf(by)==d->h) {
        float u=originX+d->left,v=originY+d->top;
        if(u==floorf(u)&&v==floorf(v))linear=false;
    }
    /* Axis-aligned sprite hot path: fixed point x advance, a Morton row
       calculated once per scanline, no float work in the pixel loop. */
    if(t&&normal&&!custom&&all&&!weight&&!rotated&&!linear&&bx==0&&ay==0){
#ifdef TMNX_STAGE_COLOR_CACHE
        if(stageColorPaint(d,t,pal,color,z,stride,xl,xr,yt,yb,originX,originY,ax,by,va,
                           vDepth,doTest,writeZ,writeC,depthWork))return;
#endif
        if(nearestPaint(d,t,decoded,pal,color,z,stride,xl,xr,yt,yb,originX,originY,ax,by,0.0f,0.0f,va,vDepth,doTest,writeZ,writeC
#ifdef TMNX_TILE_DEPTH
                        ,depthWork
#endif
        ))return;
        int step=fixed(ax/d->w),start=fixed(originX+((float)xl+0.5f-d->left)*ax/d->w);
        for(int y=yt;y<yb;y++){
            unsigned sy=clampIndex((int)floorf(originY+((float)y+0.5f-d->top)*by/d->h),t->height);
            unsigned row=tiledY(sy,t->width);
            int tx=start,off=y*stride+xl;
            for(int x=xl;x<xr;x++,off++,tx+=step){
                if(doTest&&!testValue(vDepth,z[off],s.zFunc))continue;
                unsigned sx=clampIndex(tx>>16,t->width);
                uint32_t src=decoded?decoded[sy*t->width+sx]:td_color(t->data,t->fmt,row+tiledX(sx),pal);
                unsigned a=src>>24;
                if(va!=255){a=mul8(a,va);src=(src&0xffffffu)|(a<<24);}
                if(s.alpha&&!testValue(a,(unsigned)s.aRef,s.aFunc))continue;
                if(writeZ)z[off]=vDepth;
                if(writeC&&a)color[off]=a==255?src:blendNormal(src,color[off]);
            }
        }
        return;
    }
    if(t&&!rotated&&all&&!linear&&normal&&!custom&&!weight&&(bx!=0||ay!=0)&&nearestPaint(d,t,decoded,pal,color,z,stride,xl,xr,yt,yb,originX,originY,ax,by,bx,ay,va,vDepth,doTest,writeZ,writeC
#ifdef TMNX_TILE_DEPTH
                        ,depthWork
#endif
    ))return;
    if(t&&!rotated&&all&&!linear&&custom&&thresholdPaint(d,t,color,z,stride,xl,xr,yt,yb,originX,originY,ax,bx,ay,by,vDepth,doTest,writeZ,writeC))return;
#ifdef TMNX_SHADER_TABLE
    if(t&&!rotated&&all&&!linear&&t->fmt==GPU_L8&&pal&&(custom||weight||!normal)&&
       indexedShaderPaint(d,t,pal,color,z,stride,xl,xr,yt,yb,originX,originY,ax,bx,ay,by,weight,vDepth,doTest,writeZ,writeC))return;
#endif
    if(t&&!rotated&&all&&alignedPaint(d,t,decoded,pal,color,z,stride,xl,xr,yt,yb,originX,originY,ax,bx,ay,by,linear,normal,custom,weight,vDepth,doTest,writeZ,writeC))return;
    for(int y=yt;y<yb;y++)for(int x=xl;x<xr;x++){
        unsigned off=(unsigned)(y*stride+x);
        if(doTest&&!testValue(vDepth,z[off],s.zFunc))continue;
        float dx=x+0.5f-(d->left+d->cx),dy=y+0.5f-(d->top+d->cy);
        float u=(c*dx+q*dy+d->cx)/d->w,v=(-q*dx+c*dy+d->cy)/d->h;
        if(rotated&&(u<0||u>=1||v<0||v>=1))continue;
        uint32_t src=d->color;
        if(t){
            int tx=fixed(originX+ax*u+bx*v),ty=fixed(originY+ay*u+by*v);
            src=linear?sampleLinear(t,tx,ty,pal,decoded):
                sampleNearest(t,clampIndex(tx>>16,t->width),clampIndex(ty>>16,t->height),pal,decoded);
            if(!basic){
                unsigned w=weight;
                uint32_t tint=all?d->tint.corners[0].color:lerpTint(&d->tint,u,v,&w);
                src=shade(src,tint,(int)w);
            }
        }else if(!all) {
            unsigned ignored;
            src=lerpTint(&d->tint,u,v,&ignored);
        }
        if(s.alpha&&!testValue(src>>24,(unsigned)s.aRef,s.aFunc))continue;
        if(writeZ)z[off]=vDepth;
        if(writeC)color[off]=normal?blendNormal(src,color[off]):blendAdvanced(src,color[off]);
    }
}

static void paint(const Draw*d){
#ifdef TMNX_TILE_DEPTH
    PaintDepth work={0};
    paintDraw(d,&work);
    tileDepthFinish(&work);
#else
    paintDraw(d);
#endif
}

extern void tmnxAudioServiceDuringDraw(void);
void C2D_Flush(void) {
    if(!queued)return;
    /* Upstream may have an asynchronous sheet decode. A CPU draw needs the
       completed bytes immediately, not only before the PICA frame submits. */
    dataDecodeFinish();
#ifdef TMNX_FRAME_TRACE
    const bool capture=tmnxFrameTraceInDraw();
    uint64_t rawBegin;
    const uint64_t begin=capture?tmnxFrameTraceGameTick(&rawBegin):svcGetSystemTick();
#else
    uint64_t begin=svcGetSystemTick();
#endif
    for(unsigned i=0;i<queued;i++){
        paint(&queue[i]);
        tmnxAudioServiceDuringDraw();
    }
    queued=0;
#ifdef TMNX_FRAME_TRACE
    uint64_t rawEnd;
    const uint64_t end=capture?tmnxFrameTraceGameTick(&rawEnd):svcGetSystemTick();
    rasterTicks+=end-begin;
    if(capture)tmnxFrameTraceRaster(rawBegin,rawEnd);
#else
    rasterTicks+=svcGetSystemTick()-begin;
#endif
}
static void submit(Draw *d){
    if(queued&&(queued==MAX_BATCH||queue[queued-1].texture!=d->texture))C2D_Flush();
    queue[queued++]=*d;
}
static void copyPalette(const uint8_t*src,unsigned n) {
    palette[0]=0; /* source index 0 is always clear */
    paletteBinary=true;
    for(unsigned i=1;i<n;i++){
        const unsigned a=src[4*i+3];
        palette[i]=rgba(src[4*i],src[4*i+1],src[4*i+2],a);
        if(a&&a!=255)paletteBinary=false;
    }
    for(unsigned i=n;i<256;i++)palette[i]=0;
}
bool palInit(void) {return true;}
const char *palSummary(void) {return "Xbox CPU indexed RGBA lookup; exact 8-bit palette and alpha";}
void palEnd(void){
    if(palKey){C2D_Flush();palKey=NULL;palSize=0;}
    palArmed=false;palTex=NULL;
}
void palBegin(const uint8_t*pal,int colors,const C3D_Tex*tex) {
    if(!pal||!tex){palEnd();return;}
    unsigned n=tex->fmt==GPU_L4?16:(colors>0&&colors<256?(unsigned)colors:256);
    if(palKey!=pal||palSize<n||(!palArmed&&queued&&queue[queued-1].texture!=tex)){
        C2D_Flush();copyPalette(pal,n);palKey=pal;palSize=n;
    }
    palArmed=true;palTex=tex;
}
void palDone(void){palArmed=false;palTex=NULL;}
void palForget(const uint8_t*pal){if(palKey==pal)palEnd();}

bool C2D_DrawImageAt(C2D_Image im,float x,float y,float z,const C2D_ImageTint*t,float sx,float sy);
static bool image(C2D_Image im,float left,float topY,float z,float a,const C2D_ImageTint*tint,float sx,float sy) {
    if(!active||!target||!im.tex||!im.subtex||!sx||!sy||!isfinite(sx)||!isfinite(sy))return false;
    if(!palArmed||palTex!=im.tex)palEnd();
    const float w=im.subtex->width*fabsf(sx),h=im.subtex->height*fabsf(sy);
    Draw d={.texture=im.tex,.uv=*im.subtex,.left=left,.top=topY,.w=w,.h=h,.angle=a,.z=z};
    if(a){d.cx=sx*im.subtex->width*0.5f;d.cy=sy*im.subtex->height*0.5f;d.left-=d.cx;d.top-=d.cy;}
    d.flipX=sx<0;d.flipY=sy<0;
    if(tint)d.tint=*tint;else C2D_PlainImageTint(&d.tint,0xff000000u,0.f);
    submit(&d);return true;
}
bool C2D_DrawImageAt(C2D_Image im,float x,float y,float z,const C2D_ImageTint *t,float sx,float sy){return image(im,x,y,z,0,t,sx,sy);}
bool C2D_DrawImageAtRotated(C2D_Image im,float x,float y,float z,float a,const C2D_ImageTint *t,float sx,float sy){
    if(!im.subtex)return false;
    if(a==0)return image(im,x-im.subtex->width*sx*.5f,y-im.subtex->height*sy*.5f,z,0,t,sx,sy);
    return image(im,x,y,z,a,t,sx,sy);
}
bool C2D_DrawRectSolid(float x,float y,float z,float w,float h,u32 color) {
    if(!active||!target||w<=0||h<=0)return false;
    palEnd();
    Draw d={.left=x,.top=y,.w=w,.h=h,.z=z,.color=color};
    C2D_PlainImageTint(&d.tint,color,0.f);
    submit(&d);
    return true;
}

static C3D_RenderTarget *targetNew(int physicalW,int physicalH,int logicalW,int logicalH){
    if(logicalW<=0||logicalW>1024||logicalH<=0||logicalH>1024)return NULL;
    C3D_RenderTarget *t=malloc(sizeof(*t));
    if(!t)return NULL;
    size_t n=(size_t)logicalW*logicalH;
    void *c=calloc(n,sizeof(uint32_t)),*z=calloc(n,sizeof(uint32_t));
    if(!c||!z){free(c);free(z);free(t);return NULL;}
    *t=(C3D_RenderTarget){.frameBuf={(uint16_t)physicalW,(uint16_t)physicalH,c},.logicalW=logicalW,.logicalH=logicalH,.depth=z};
    framebufferBytes+=sizeof(*t)+n*8;
    return t;
}
C3D_RenderTarget *C3D_RenderTargetCreate(int w,int h,int color,int depth){
    (void)color;(void)depth;
    return targetNew(w,h,w,h);
}
C3D_RenderTarget *C2D_CreateScreenTarget(int screen,int eye){
    if(eye!=GFX_LEFT)return NULL; /* Xbox has one view, not stereo. */
    if(screen==GFX_TOP){
        if(!top){
            top=targetNew(240,400,400,240);
#ifdef TMNX_TILE_DEPTH
            if(top)tileDepthCleared(top); /* Owned calloc-zeroed depth. */
#endif
        }
        return top;
    }
    if(screen==GFX_BOTTOM){
        if(!bottom)bottom=targetNew(240,320,320,240);
        return bottom;
    }
    return NULL;
}
void C3D_RenderTargetDelete(C3D_RenderTarget *t){
    if(!t)return;
    if(target==t){C2D_Flush();target=NULL;}
    boundInvalidate(t);
#ifdef TMNX_TILE_DEPTH
    tmnxZInvalidate(&tileDepth,t);
#endif
    if(top==t){
#ifdef TMNX_STAGE_COLOR_CACHE
        stageColorDrop();
#endif
        top=NULL;
    }
    if(bottom==t)bottom=NULL;
    framebufferBytes-=sizeof(*t)+(size_t)t->logicalW*t->logicalH*8;
    free(t->frameBuf.colorBuf);free(t->depth);free(t);
}
void C2D_SceneBegin(C3D_RenderTarget *t){
    C2D_Flush();target=t;
#ifdef TMNX_TILE_DEPTH
    (void)tileDepthMatches(t);
#endif
}
void C2D_SceneSize(float w,float h,bool tilted){
    if(!target) return;
    if((int)(w*h)!=(int)(target->frameBuf.width*target->frameBuf.height))return;
    C2D_Flush();
#ifdef TMNX_TILE_DEPTH
    if(target->logicalW!=(int)(tilted?h:w)||target->logicalH!=(int)(tilted?w:h))
        tmnxZInvalidate(&tileDepth,target);
#endif
    target->logicalW=(int)(tilted?h:w);target->logicalH=(int)(tilted?w:h);
}
void C2D_TargetClear(C3D_RenderTarget *t,u32 c){
    if(!t)return;
    C2D_Flush();
    uint32_t *p=t->frameBuf.colorBuf, *z=(uint32_t*)t->depth;
    const size_t n=(size_t)t->logicalW*t->logicalH;
    if(c==0||c==0xffffffffu)memset(p,(int)c,n*sizeof(*p));
    else for(size_t i=0;i<n;i++)p[i]=c;
    memset(z,0,n*sizeof(*z));
    boundCleared(t);
#ifdef TMNX_TILE_DEPTH
    tileDepthCleared(t);
#endif
    if(t==top)topDirty=true;
}
void C2D_SetTintMode(int mode){
    if(s.tint!=mode){C2D_Flush();s.tint=mode;memset(s.env+2,0,sizeof(s.env[2]));}
}
bool C2D_Init(size_t count){active=count!=0;return active;}
void C2D_Prepare(void){
    s=(State){.depth=true,.zFunc=GPU_GEQUAL,.zMask=GPU_WRITE_ALL,.aFunc=GPU_ALWAYS,
        .srcRgb=GPU_SRC_ALPHA,.dstRgb=GPU_ONE_MINUS_SRC_ALPHA,.srcA=GPU_SRC_ALPHA,.dstA=GPU_ONE_MINUS_SRC_ALPHA,
        .tint=C2D_TintSolid};
}
void C2D_Fini(void){C2D_Flush();active=false;}
bool C3D_Init(size_t size){return size!=0;}
void C3D_Fini(void){
    C2D_Flush();C3D_RenderTargetDelete(top);C3D_RenderTargetDelete(bottom);
    free(etc);etc=NULL;etcCapacity=0;etcKey=NULL;
}
bool C3D_FrameBegin(int flags){
    (void)flags;C2D_Flush();rasterTicks=0;frameStart=svcGetSystemTick();
#ifdef TMNX_STAGE_COLOR_CACHE
    stageColorFrameBegin();
#endif
    return active;
}
void C3D_FrameEnd(int flags){__wrap_C3D_FrameEnd((uint8_t)flags);}
static unsigned rgb565(uint32_t rgba){return ((rgba&0xf8)<<8)|((rgba&0xfc00)>>5)|((rgba&0xf80000)>>19);}
void __real_C3D_FrameEnd(uint8_t flags){
    (void)flags;
    C2D_Flush();
    rasterMs=(float)((double)rasterTicks/CPU_TICKS_PER_MSEC);
    processMs=(float)((double)(svcGetSystemTick()-frameStart-rasterTicks)/CPU_TICKS_PER_MSEC);
    if(topDirty&&top&&present)present(top->frameBuf.colorBuf,top->logicalW,top->logicalH,top->logicalW,presentUser);
    topDirty=false;
}
void C3D_FrameSync(void){C2D_Flush();}
float C3D_GetProcessingTime(void){return processMs;}
float C3D_GetDrawingTime(void){return rasterMs;}
void C3D_AlphaTest(bool on,int compare,int ref){s.alpha=on;s.aFunc=compare;s.aRef=ref;}
void C3D_DepthTest(bool on,int compare,int mask){s.depth=on;s.zFunc=compare;s.zMask=mask;}
void C3D_BlendingColor(u32 c){s.blend=c;}
void C3D_AlphaBlend(int eqRgb,int eqA,int srcRgb,int dstRgb,int srcA,int dstA){
    (void)eqRgb;(void)eqA; /* UPSTREAM uses only GPU_BLEND_ADD. */
    s.srcRgb=srcRgb;s.dstRgb=dstRgb;s.srcA=srcA;s.dstA=dstA;
}
C3D_TexEnv *C3D_GetTexEnv(int i){return i>=0&&i<6?s.env+i:NULL;}
/* An untouched channel is GPU_PREVIOUS with the REPLACE operation. */
void C3D_TexEnvInit(C3D_TexEnv *env){
    if(!env)return;
    memset(env,0,sizeof(*env));
    env->rgb[0]=env->alpha[0]=GPU_PREVIOUS;
}
void C3D_TexEnvColor(C3D_TexEnv *e,u32 c){if(e)e->color=c;}
void C3D_TexEnvFunc(C3D_TexEnv *e,int mask,int op){
    if(e){if(mask&C3D_RGB)e->rgbFunc=op;if(mask&C3D_Alpha)e->alphaFunc=op;}
}
static void setSlots(int *dst,int a,int b,int c){dst[0]=a;dst[1]=b;dst[2]=c;}
void C3D_TexEnvOpAlpha(C3D_TexEnv *e,int a,int b,int c){if(e)setSlots(e->alphaOp,a,b,c);}
void C3D_TexEnvOpRgb(C3D_TexEnv *e,int a,int b,int c){if(e)setSlots(e->rgbOp,a,b,c);}
void C3D_TexEnvSrc(C3D_TexEnv *e,int mask,int a,int b,int c){
    if(e){if(mask&C3D_RGB)setSlots(e->rgb,a,b,c);if(mask&C3D_Alpha)setSlots(e->alpha,a,b,c);}
}
uint8_t *tmnxRenderFramebuffer(int screen,int eye,uint16_t *width,uint16_t *height){
    if(eye!=GFX_LEFT)return NULL;
    if(screen==GFX_BOTTOM){
        if(width)*width=240;
        if(height)*height=320;
        return (uint8_t*)bottomReadback;
    }
    if(screen!=GFX_TOP || !top)return NULL;
    if(width)*width=240;
        if(height)*height=400;
    C2D_Flush();
    const uint32_t *p=top->frameBuf.colorBuf;
    for(unsigned x=0;x<400;x++)for(unsigned y=0;y<240;y++){
        uint32_t c=p[y*400+x];
        uint8_t *b=topReadback+(x*240+239-y)*3;
        b[0]=(uint8_t)(c>>16);b[1]=(uint8_t)(c>>8);b[2]=(uint8_t)c;
    }
    return topReadback;
}
int tmnxRenderFramebufferFormat(int screen){return screen==GFX_BOTTOM?GSP_RGB565_OES:GSP_BGR8_OES;}
void C3D_SyncDisplayTransfer(const u32*src,u32 in,u32*dest,u32 out,u32 flags){
    /* Upstream's sole caller makes an offscreen 3DS bottom-screen RGB565
       readback. It expects columns, starting at the screen's lower edge. */
    if(!src||!dest||in!=out||(flags&(1u<<1|1u<<3|0xffu<<24))||
        ((flags>>8)&15)!=GX_TRANSFER_FMT_RGBA8||((flags>>12)&15)!=GX_TRANSFER_FMT_RGB565)return;
    unsigned h=in&65535,w=in>>16;
    if(!w||!h||w>1024||h>1024)return;
    uint16_t *ptr=(uint16_t*)dest;
    for(unsigned x=0;x<w;x++)for(unsigned y=0;y<h;y++)
        ptr[x*h+((flags&1)?y:h-1-y)]=(uint16_t)rgb565(src[y*w+x]);
}

/* Non-authored debug/fallback text only. Shipped UI and HUD still read the
   original packed game fonts via font.c. The XboxDev public-domain system
   font avoids bundling Nintendo's BIOS fonts. */
static const uint8_t debugGlyph[256*16]={
#include <hal/font_unscii_16.h>
};
C2D_TextBuf C2D_TextBufNew(size_t n){return calloc(n?n:1,1);}
void C2D_TextBufClear(C2D_TextBuf b){(void)b;}
const char *C2D_TextParse(C2D_Text*t,C2D_TextBuf b,const char*src){
    (void)b;
    const char *p=src;float row=0,wide=0,lines=1;
    for(;*p;p++)if(*p=='\n'){if(row>wide)wide=row;row=0;lines++;}else row+=8;
    *t=(C2D_Text){.text=src,.width=fmaxf(wide,row),.lines=lines};
    return p;
}
void C2D_TextOptimize(C2D_Text*t){(void)t;}
void C2D_TextGetDimensions(const C2D_Text*t,float sx,float sy,float*w,float*h){
    if(w)*w=t->width*sx;
    if(h)*h=t->lines*16.f*sy;
}
void C2D_DrawText(const C2D_Text*t,int flags,float x,float y,float z,float sx,float sy,...){
    if(!t||!t->text||sx<=0||sy<=0)return;
    /* Keep the C2D ABI: all callers pass seven fixed arguments, including
       float scaleY. Clang's builtin locates varargs using the actual i386
       stack slots. A promoted double here would break the C2D signature. */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wvarargs"
#endif
    va_list args;va_start(args,sy);
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
    uint32_t color=flags&C2D_WithColor?va_arg(args,uint32_t):0xffffffffu;
    float width=flags&C2D_WordWrap?(float)va_arg(args,double):0;
    va_end(args);
    const float start=x;
    for(const unsigned char*p=(const unsigned char*)t->text;*p;p++){
        if(*p=='\n'){x=start;y+=16*sy;continue;}
        if(width>0&&x>start&&x-start+8*sx>width){x=start;y+=16*sy;}
        const uint8_t *glyph=debugGlyph+16*(*p);
        for(unsigned j=0;j<16;j++){
            unsigned i=0;
            while(i<8){
                while(i<8&&!(glyph[j]&(0x80u>>i)))i++;
                unsigned left=i;
                while(i<8&&(glyph[j]&(0x80u>>i)))i++;
                if(left<i)C2D_DrawRectSolid(x+left*sx,y+j*sy,z,(i-left)*sx,sy,color);
            }
        }
        x+=8*sx;
    }
}
