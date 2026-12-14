/* Optional platform-only compiled palette shaders and two-lane exact
 * depth/color kernels. Never changes draw order, filtering or coverage. */
#if defined(TMNX_RASTER_LANES) && defined(__MMX__) && (defined(__i386__) || defined(__x86_64__))
#include <mmintrin.h>
/* Width is a deliberate alias-safe, unaligned x86 load. Freestanding
 * NXDK must not expand this into two calls to the libc memcpy loop. */
typedef struct __attribute__((packed,may_alias)){ __m64 value; } LanePair;
static inline __m64 laneLoad(const uint32_t *p){return ((const LanePair *)p)->value;}
static inline void laneStore(uint32_t *p,__m64 v){((LanePair *)p)->value=v;}
static inline __m64 laneSelect(__m64 use,__m64 on,__m64 off){
    return _mm_or_si64(_mm_and_si64(on,use),_mm_andnot_si64(use,off));
}
static inline __m64 laneLessEq(__m64 a,__m64 b,__m64 all,__m64 sign){
    return _mm_xor_si64(_mm_cmpgt_pi32(_mm_xor_si64(a,sign),_mm_xor_si64(b,sign)),all);
}
/* Exact binary-alpha pass. The current renderer still advances each
 * sample through the original axis maps. Includes transparent texels
 * that must write depth when alpha test is disabled. */
static bool laneIndex(const Draw*d,const C3D_Tex*t,const uint32_t*pal,
       uint32_t *color,uint32_t *z,int stride,int xl,int yt,int yb,unsigned width,
       const unsigned*xOff,bool packed,float originX,float originY,float bx,float by,
       unsigned vDepth,unsigned zMax,unsigned alphaReq,bool useZ,bool writeC) {
    if((unsigned)(yb-yt)>1024||width*(unsigned)(yb-yt)<768)return false;
    for(unsigned i=0;i<256;++i){
        unsigned a=pal[i]>>24;
        if(a&&a!=255)return false;
    }
    unsigned rowMap[1024];
    /* Complete ALL x87 work before any MMX instruction. */
    for(int y=yt;y<yb;y++){
        if(packed){
            const float dy=y+0.5f-(d->top+d->cy);
            float v=(dy+d->cy)/d->h;
            rowMap[y-yt]=tiledX(clampIndex(fixed(originX+bx*v)>>16,t->width));
        }else{
            unsigned sy=clampIndex((int)floorf(originY+((float)y+0.5f-d->top)*by/d->h),t->height);
            rowMap[y-yt]=tiledY(sy,t->width);
        }
    }
    const uint8_t *base=t->data;
    const __m64 all=_mm_set1_pi32(-1),sgn=_mm_set1_pi32((int)0x80000000u);
    const __m64 newZ=_mm_set1_pi32(vDepth),lim=_mm_set1_pi32(zMax);
#define TMNX_LANE_INDEX(TEST,CLIP,COLOR) do { \
    for(int y=yt;y<yb;y++){ \
        const uint8_t*p=td_l8_row(t,packed,rowMap[y-yt]); \
        uint32_t *dp=z+y*stride+xl,*cp=color+y*stride+xl; \
        unsigned x=0; \
        for(;x+1<width;x+=2){ \
            __m64 old=TEST?laneLoad(dp+x):all; \
            __m64 ok=TEST?laneLessEq(old,lim,all,sgn):all; \
            uint32_t c0=pal[td_i8(p,rowMap[y-yt],xOff[x])],c1=pal[td_i8(p,rowMap[y-yt],xOff[x+1])]; \
            __m64 pix=_mm_set_pi32(c1,c0),opaque=_mm_srai_pi32(pix,31); \
            __m64 dz=CLIP?_mm_and_si64(ok,opaque):ok; \
            laneStore(dp+x,(TEST||CLIP)?laneSelect(dz,newZ,TEST?old:laneLoad(dp+x)):newZ); \
            if(COLOR)laneStore(cp+x,laneSelect(_mm_and_si64(ok,opaque),pix,laneLoad(cp+x))); \
        } \
        if(x<width&&(!TEST||dp[x]<=zMax)){ \
            const uint32_t src=pal[td_i8(p,rowMap[y-yt],xOff[x])];const bool opaque=src>>24; \
            if(!CLIP||opaque){dp[x]=vDepth;if(COLOR&&opaque)cp[x]=src;} \
        } \
    } \
}while(0)
#define TMNX_LANE_CLIP(TEST,COLOR) do {if(alphaReq){TMNX_LANE_INDEX(TEST,1,COLOR);}else{TMNX_LANE_INDEX(TEST,0,COLOR);}}while(0)
    if(useZ){if(writeC){TMNX_LANE_CLIP(1,1);}else{TMNX_LANE_CLIP(1,0);}}
    else {if(writeC){TMNX_LANE_CLIP(0,1);}else{TMNX_LANE_CLIP(0,0);}}
#undef TMNX_LANE_CLIP
#undef TMNX_LANE_INDEX
    _mm_empty();
    return true;
}
static void laneDepthSpan(uint32_t *z,unsigned n,uint32_t lim,uint32_t depth,bool test){
    unsigned i=0;
    if(n>=12){
        const __m64 sgn=_mm_set1_pi32((int)0x80000000u),all=_mm_set1_pi32(-1);
        const __m64 v=_mm_set1_pi32(depth),max=_mm_set1_pi32(lim);
        if(test)for(;i+1<n;i+=2){
            const __m64 old=laneLoad(z+i);
            laneStore(z+i,laneSelect(laneLessEq(old,max,all,sgn),v,old));
        }else for(;i+1<n;i+=2)laneStore(z+i,v);
        _mm_empty();
    }
    if(test)for(;i<n;i++) {if(z[i]<=lim)z[i]=depth;}
    else for(;i<n;i++)z[i]=depth;
}
#endif

#ifdef TMNX_SHADER_TABLE
typedef struct {uint32_t color;uint16_t pre[4];uint8_t factor[4];} IndexShader;
static inline unsigned tableBlendByte(unsigned p,unsigned f,unsigned dst){
    unsigned v=p+f*dst;
    v=(v+(v>>8))>>8;
    return v>255?255:v;
}
static inline uint32_t tableBlend(const IndexShader *c,uint32_t dst){
    return rgba(tableBlendByte(c->pre[0],c->factor[0],ch(dst,0)),
                tableBlendByte(c->pre[1],c->factor[1],ch(dst,1)),
                tableBlendByte(c->pre[2],c->factor[2],ch(dst,2)),
                tableBlendByte(c->pre[3],c->factor[3],ch(dst,3)));
}
/* Dynamic nearest-P8 shader table: a palette index in a particular
   draw always maps to the same min/max-tested RGBA and factors. Linear
   filtering operates before shading and is never moved into this table. */
static bool indexedShaderPaint(const Draw*d,const C3D_Tex*t,const uint32_t*pal,uint32_t *color,uint32_t *z,int stride,
       int xl,int xr,int yt,int yb,float originX,float originY,float ax,float bx,float ay,float by,
       unsigned weight,uint32_t vDepth,bool doTest,bool writeZ,bool writeC){
    const unsigned n=(unsigned)(xr-xl),height=(unsigned)(yb-yt);
    if(n*height<512||n>1024)return false;
    if(s.alpha&&(s.aRef<0||s.aRef>255))return false;
    const unsigned alphaReq=s.alpha&&s.aFunc==GPU_GREATER?(unsigned)s.aRef+1:
                            s.alpha&&s.aFunc==GPU_GEQUAL?(unsigned)s.aRef:0;
    if(alphaReq>255)return true;
    if(doTest&&s.zFunc==GPU_GREATER&&!vDepth)return true;
    const bool useZ=doTest&&(s.zFunc==GPU_GEQUAL||s.zFunc==GPU_GREATER);
    const unsigned zMax=vDepth-(doTest&&s.zFunc==GPU_GREATER?1u:0u);
    const bool packed=bx!=0||ay!=0;
    if(packed&&(ax!=0||by!=0))return false;
    const bool normal=stateDefault()!=0;
    unsigned off[1024];
    for(unsigned x=0;x<n;x++){
        const float dx=(int)(x+xl)+0.5f-(d->left+d->cx);
        float u=(dx+d->cx)/d->w;
        off[x]=packed?tiledY(clampIndex(fixed(originY+ay*u)>>16,t->height),t->width):
                      tiledX(clampIndex(fixed(originX+ax*u)>>16,t->width));
    }
    IndexShader tbl[256];
    bool seen[256]={0};
    const uint32_t tint=d->tint.corners[0].color;
    for(int y=yt;y<yb;y++){
        const float dy=y+0.5f-(d->top+d->cy);
        const float u=(dy+d->cy)/d->h;
        const unsigned yAddr=packed?tiledX(clampIndex(fixed(originX+bx*u)>>16,t->width)):
                              tiledY(clampIndex(fixed(originY+by*u)>>16,t->height),t->width);
        const uint8_t *p=td_l8_row(t,packed,yAddr);
        uint32_t *cp=color+y*stride+xl,*zp=z?z+y*stride+xl:NULL;
        for(unsigned x=0;x<n;x++){
            if(useZ&&zp[x]>zMax)continue;
            unsigned i=td_i8(p,yAddr,off[x]);
            IndexShader *row=tbl+i;
            if(!seen[i]){
                const uint32_t v=row->color=shade(pal[i],tint,(int)weight);
                const unsigned a=v>>24;
                if(!normal&&writeC){
                    const unsigned src=factor(s.srcRgb,a),dst=factor(s.dstRgb,a);
                    for(unsigned c=0;c<3;c++){row->pre[c]=(uint16_t)(ch(v,c)*src+128);row->factor[c]=(uint8_t)dst;}
                    row->pre[3]=(uint16_t)(a*factor(s.srcA,a)+128);
                    row->factor[3]=(uint8_t)factor(s.dstA,a);
                }
                seen[i]=true;
            }
            if((row->color>>24)<alphaReq)continue;
            if(writeZ)zp[x]=vDepth;
            if(writeC)cp[x]=normal?blendNormal(row->color,cp[x]):tableBlend(row,cp[x]);
        }
    }
    return true;
}
#endif
