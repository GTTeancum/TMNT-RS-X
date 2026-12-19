#ifdef TMNX_TILE_DEPTH
#include "depth-index.inl"
#endif

/* Both backends consume the original nearest maps. Only cooked L8 needs
 * dictionary scratch. Nonbinary or faded palettes keep scalar shading. */
static bool mappedIndexedPaint(const Draw*d,const C3D_Tex*t,const uint32_t*pal,
       uint32_t *color,uint32_t *z,int stride,int xl,int yt,int yb,unsigned width,
       const unsigned*xOff,bool packed,float originX,float originY,float bx,float by,
       unsigned va,uint32_t vDepth,uint32_t zMax,unsigned alphaReq,bool useZ,bool writeC
#ifdef TMNX_TILE_DEPTH
       ,PaintDepth *depthWork
#endif
) {
    const unsigned height=(unsigned)(yb-yt);
    if(!width||width>TMNX_INDEX_DIM||!height||height>TMNX_INDEX_DIM||width*height<768)return false;
#if defined(TMNX_RASTER_LANES) && defined(TMNX_XBOX_MMX_KERNELS)
    const bool lanes=va==255&&pal==palette&&paletteBinary;
#else
    const bool lanes=false;
#endif
    const TmTd *dict=td_current;
    TmnxIndexBands *bands=NULL;
#if !defined(TMNX_LEGACY_INDEXED_SAMPLING) && !defined(TMNX_TD_ROWS)
    TmnxIndexBands scratch;
    /* The resident TD loader already validates key bytes, extent and IDs.
     * Require its power-of-two cooked L8 shape before separating the maps. */
    const unsigned tw=t->width,th=t->height;
    if(dict&&tw>=8&&th>=8&&tw<=TMNX_INDEX_DIM&&th<=TMNX_INDEX_DIM&&
        !(tw&(tw-1u))&&!(th&(th-1u))&&dict->raw==tw*th&&
        dict->shift>=3&&dict->shift<=TMNX_INDEX_LOW_BITS&&indexedBandsMap(&scratch,dict,xOff,width))
        bands=&scratch;
#endif
    if(!lanes&&!bands)return false;
    unsigned rowMap[TMNX_INDEX_DIM];
    /* Complete all floating-point mapping before entering the integer kernel. */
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
#ifdef TMNX_TILE_DEPTH
#if defined(TMNX_COOKED_BAND_SWEEP) && defined(TMNX_RASTER_LANES) && defined(TMNX_XBOX_MMX_KERNELS)
    if(lanes&&bands&&writeC&&depthWork->ranges){
        /* Exactly the already-admitted binary palette and same two authored
         * integer maps; no texture/palette memoization across draws. */
        const DepthMappedIndex m={.clip=depthWork->clip,.ranges=depthWork->ranges,
            .tex=t->data,.dict=dict,.pal=pal,.xOff=xOff,.rowMap=rowMap,.bands=bands,
            .color=color,.z=z,.stride=(unsigned)stride,.alphaReq=alphaReq,.depth=vDepth,
            .zMax=zMax,.writeC=writeC,.lanes=lanes};
        if(paintIndexedBandSweep(&m,depthWork->plan,depthWork->mode)){
            depthWork->handled=true;
            return true;
        }
    }
#endif
    const unsigned oldFlags=(useZ?TMNX_ZTEST:0u)|TMNX_ZWRITE;
    if(depthWork->ranges&&depthWork->mode!=TMNX_ZUNKNOWN&&
        (depthWork->plan.mixed||depthWork->plan.flags!=oldFlags)){
        uint32_t mod[256];
        if(va!=255){
            for(unsigned i=0;i<256;i++)mod[i]=sourceModAlpha(pal[i],va);
            pal=mod;
        }
        const DepthMappedIndex m={.clip=depthWork->clip,.ranges=depthWork->ranges,
            .tex=t->data,.dict=dict,.pal=pal,.xOff=xOff,.rowMap=rowMap,.bands=bands,
            .color=color,.z=z,.stride=(unsigned)stride,.alphaReq=alphaReq,.depth=vDepth,
            .zMax=zMax,.writeC=writeC,.lanes=lanes};
        paintDepthIndex(&m,depthWork->plan,depthWork->mode);
        depthWork->handled=true;
        return true;
    }
    /* No extra benefit: keep the existing whole-draw loop. Only the
       untested, zero-threshold case is a guaranteed complete fill. */
    if(depthWork->ranges)depthWork->full=!useZ&&!alphaReq;
#endif
#if defined(TMNX_RASTER_LANES) && defined(TMNX_XBOX_MMX_KERNELS)
    if(lanes){
        tmnxMmxIndexed(t->data,dict,pal,color+yt*stride+xl,z+yt*stride+xl,
            (unsigned)stride,width,height,xOff,rowMap,bands,
#ifdef TMNX_TILE_DEPTH
            0,
#endif
            vDepth,zMax,alphaReq,useZ,writeC);
        return true;
    }
#endif
    if(!bands)return false;
    uint32_t mod[256];
    if(va!=255){
        for(unsigned i=0;i<256;i++)mod[i]=sourceModAlpha(pal[i],va);
        pal=mod;
    }
    for(unsigned y=0;y<height;y++){
        const unsigned low=indexedBandsRow(bands,dict,rowMap[y]);
        uint32_t *cp=color+((unsigned)yt+y)*(unsigned)stride+(unsigned)xl;
        uint32_t *dp=z+((unsigned)yt+y)*(unsigned)stride+(unsigned)xl;
        for(unsigned x=0;x<width;x++){
            if(useZ&&dp[x]>zMax)continue;
            const uint32_t src=pal[indexedBandsSample(bands,low,x)];
            const unsigned a=src>>24;
            if(a<alphaReq)continue;
            dp[x]=vDepth;
            if(writeC&&a)cp[x]=a==255?src:blendNormal(src,cp[x]);
        }
    }
    return true;
}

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
/* The guarded full-tint path repeats the original shader row formula
   exactly. Do not substitute nearestPaint's stepped-X sampler. */
#if defined(TMNX_FLAT_SHADOW_LANES) && defined(TMNX_XBOX_MMX_KERNELS) && !defined(TMNX_TD_ROWS)
static inline unsigned indexedShaderRow(const Draw*d,const C3D_Tex*t,int y,
       float originX,float originY,float bx,float by,bool packed){
    const float dy=y+0.5f-(d->top+d->cy);
    const float u=(dy+d->cy)/d->h;
    return packed?tiledX(clampIndex(fixed(originX+bx*u)>>16,t->width)):
                  tiledY(clampIndex(fixed(originY+by*u)>>16,t->height),t->width);
}
#endif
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
#if defined(TMNX_FLAT_SHADOW_LANES) && defined(TMNX_XBOX_MMX_KERNELS) && !defined(TMNX_TD_ROWS)
    /* Both original plain-black shadow passes. No role name, asset-name,
       coverage reuse or second-pass elision. Nonzero threshold 1 is exact
       from unmodified raw palette alpha for vertex multipliers >= 128. */
    const unsigned va=d->tint.corners[0].color>>24;
    if(normal&&writeZ&&color&&z&&color!=z&&s.depth&&height<=1024&&n>=8&&
       weight==255&&s.tint==C2D_TintSolid&&(d->tint.corners[0].color&0x00ffffffu)==0&&
       va>=128&&va<255&&s.alpha&&s.aFunc==GPU_GREATER&&s.aRef==0&&
       !(s.env[4].rgbFunc|s.env[4].alphaFunc|s.env[5].rgbFunc|s.env[5].alphaFunc)&&
       ((writeC&&s.zFunc==GPU_GREATER)||(!writeC&&s.zFunc==GPU_ALWAYS))){
        unsigned rows[1024];
        for(int y=yt;y<yb;y++)rows[y-yt]=indexedShaderRow(d,t,y,originX,originY,bx,by,packed);
        tmnxMmxFlatShadow(t->data,td_current,pal,color+yt*stride+xl,z+yt*stride+xl,
            (unsigned)stride,n,height,off,rows,vDepth,zMax,va,useZ,writeC);
        return true;
    }
#endif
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
