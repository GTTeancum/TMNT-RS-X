/* SPDX-License-Identifier: GPL-3.0-or-later
 * One stock-view-sized, source-addressed color window for the largest
 * repeatedly visible ordinary cooked-L8 draw. This is not a saved frame:
 * depth, draw order, clipping and destination color still belong to this
 * draw. Only immutable, nearest, binary-alpha source colors are retained.
 *
 * Included after target-depth.inl in the non-MMX renderer TU. All copies
 * and stores below use integer GPRs, no MMX/x87 state changes or fences.
 */
enum {
    STAGE_COLOR_TW = 32, STAGE_COLOR_TH = 8,
    STAGE_COLOR_COLS = (MAX_SCREEN_W + 2 * STAGE_COLOR_TW - 2) / STAGE_COLOR_TW,
    STAGE_COLOR_ROWS = (MAX_SCREEN_H + 2 * STAGE_COLOR_TH - 2) / STAGE_COLOR_TH,
    STAGE_COLOR_SLOTS = STAGE_COLOR_COLS * STAGE_COLOR_ROWS,
    STAGE_COLOR_FILL_BUDGET = 32,
    STAGE_COLOR_MIN_AREA = 32768,
    STAGE_COLOR_FREE_FLOOR = 12u * 1024u * 1024u,
};
typedef struct {
    uint32_t rgba[STAGE_COLOR_TH][STAGE_COLOR_TW];
    uint32_t opaque[STAGE_COLOR_TH];
} StageColorTile;
typedef struct {
    /* The wrap is for *slots* only. Each tag is the exact source coord;
       life/dimensions/palette belong to the current single owner. */
    uint16_t key[STAGE_COLOR_SLOTS];
    StageColorTile tile[STAGE_COLOR_SLOTS];
} StageColorBank;
typedef struct {
    uint32_t life;
    unsigned w,h,area;
    uint32_t values[256];
} StageColorSelection;
_Static_assert(STAGE_COLOR_COLS == 14 && STAGE_COLOR_ROWS == 31,
               "one complete unaligned stock viewport must fit");
_Static_assert(sizeof(StageColorBank) <= 450u * 1024u, "limit optional source cache");
static StageColorBank *stageColorBank;
static StageColorSelection stageColorOwner,stageColorPrior,stageColorBest;
static unsigned stageColorBudget,stageColorIdle,stageColorPoll,stageColorRetry;
static bool stageColorUsed;
extern uint32_t tmnxTdColorCacheLife(const TmTd *);

static inline size_t stageColorBytes(void){return stageColorBank?sizeof(*stageColorBank):0;}
static void stageColorDrop(void) {
    free(stageColorBank);
    stageColorBank=NULL;
    stageColorOwner.life=stageColorPrior.life=stageColorBest.life=0;
    stageColorIdle=stageColorPoll=0;
}
void tmnxRenderForgetStageColor(uint32_t life) {
    if(!life)return;
    if(stageColorOwner.life==life)stageColorDrop();
    else {
        if(stageColorPrior.life==life)stageColorPrior.life=0;
        if(stageColorBest.life==life)stageColorBest.life=0;
    }
}
static void stageColorFrameBegin(void){
    if(stageColorRetry)--stageColorRetry;
    if(stageColorBank) {
        stageColorIdle=stageColorUsed?0:stageColorIdle+1;
        if(stageColorIdle>=4)stageColorDrop();
        else if((++stageColorPoll&15u)==0 && linearSpaceFree()<STAGE_COLOR_FREE_FLOOR){
            stageColorDrop();
            stageColorRetry=32;
        }
    }
    if(!stageColorBank){
        if(stageColorBest.life)stageColorPrior=stageColorBest;
        else stageColorPrior.life=0;
    }
    stageColorBest.life=0;
    stageColorUsed=false;
    stageColorBudget=STAGE_COLOR_FILL_BUDGET;
}
static inline bool stageColorSame(const StageColorSelection *p,uint32_t life,unsigned w,unsigned h,
                                  const uint32_t *pal){
    return p->life==life && p->w==w && p->h==h && !memcmp(p->values,pal,sizeof p->values);
}
static void stageColorConsider(uint32_t life,unsigned w,unsigned h,unsigned area,const uint32_t *pal){
    if(stageColorBest.life&&stageColorBest.area>=area)return;
    stageColorBest.life=life;stageColorBest.w=w;stageColorBest.h=h;stageColorBest.area=area;
    memcpy(stageColorBest.values,pal,sizeof stageColorBest.values);
}
static bool stageColorAcquire(uint32_t life,unsigned w,unsigned h,unsigned area,const uint32_t *pal){
    if(stageColorBank)return stageColorSame(&stageColorOwner,life,w,h,pal);
    if(stageColorRetry||!stageColorSame(&stageColorPrior,life,w,h,pal)){
        stageColorConsider(life,w,h,area,pal);
        return false;
    }
    /* This bank is expendable. Don't consume the existing stock co-op
       reserve (8 MiB), even before the game runs its own admissions. Watch
       known physical free pages, not the asset planner's estimate. */
    if(linearSpaceFree()>=STAGE_COLOR_FREE_FLOOR+sizeof(*stageColorBank))
        stageColorBank=malloc(sizeof(*stageColorBank));
    if(!stageColorBank){
        stageColorConsider(life,w,h,area,pal);
        stageColorRetry=32;
        return false;
    }
    memset(stageColorBank->key,0,sizeof stageColorBank->key);
    stageColorOwner=stageColorPrior; /* byte-equal to the actual palette above */
    stageColorIdle=stageColorPoll=0;
    stageColorPrior.life=stageColorBest.life=0;
    return true;
}

static inline unsigned stageColorSlot(unsigned tx,unsigned ty){
    return (ty%STAGE_COLOR_ROWS)*STAGE_COLOR_COLS+(tx%STAGE_COLOR_COLS);
}
static inline unsigned stageColorKey(unsigned tx,unsigned ty){return 1u+ty*32u+tx;}
static void stageColorFill(StageColorTile *dest,const TmTd *dict,unsigned tw,unsigned tx,unsigned ty){
    /* One 32x8 source rectangle consists of four adjacent 8x8 Morton
       blocks, exactly 256 bytes. Its base is 256-byte aligned. An aligned
       256-byte interval is contained by a 512-byte key, and is a multiple
       of each smaller valid key width. Never gather beyond a key's bytes. */
    uint8_t ids[STAGE_COLOR_TW*STAGE_COLOR_TH];
    const unsigned first=ty*STAGE_COLOR_TH*tw+tx*STAGE_COLOR_TW*8u;
    const unsigned run=tmnxZMin(sizeof ids,dict->mask+1u);
    for(unsigned j=0;j<sizeof ids;j+=run){
        const unsigned off=first+j;
        memcpy(ids+j,td_block(dict,off)+(off&dict->mask),run);
    }
    const uint32_t *pal=stageColorOwner.values;
    for(unsigned iy=0;iy<STAGE_COLOR_TH;iy++){
        unsigned mask=0;
        const uint8_t *p=ids+tiledY(iy,STAGE_COLOR_TW);
        for(unsigned ix=0;ix<STAGE_COLOR_TW;ix++){
            const uint32_t src=pal[p[tiledX(ix)]];
            dest->rgba[iy][ix]=src;
            mask|=(src>>31)<<ix; /* only exact alpha 0 or 255 is admitted */
        }
        dest->opaque[iy]=mask;
    }
}
static inline uint32_t stageColorBits(unsigned n){return n==32u?UINT32_MAX:(1u<<n)-1u;}
static inline void stageColorCopy(uint32_t *p,const uint32_t *q,unsigned n){
#if defined(TMNX_XBOX) && defined(__i386__)
    __asm__ volatile("cld; rep movsl" : "+D"(p),"+S"(q),"+c"(n) : : "cc","memory");
#else
    memcpy(p,q,(size_t)n*sizeof(*p));
#endif
}
static inline void stageColorSetDepth(uint32_t *out,uint32_t value,unsigned n){
#if defined(TMNX_XBOX) && defined(__i386__)
    __asm__ volatile("cld; rep stosl" : "+D"(out),"+c"(n) : "a"(value) : "cc","memory");
#else
    for(unsigned i=0;i<n;i++)out[i]=value;
#endif
}
static inline void stageColorBlitRow(uint32_t *out,const uint32_t *src,unsigned first,
                                     unsigned n,uint32_t coverage,uint32_t opaque){
    uint32_t bits=opaque&coverage;
    if(bits==coverage){stageColorCopy(out,src+first,n);return;}
    while(bits){
        const unsigned from=(unsigned)__builtin_ctz(bits);
        const uint32_t tail=bits>>from;
        const unsigned count=tail==UINT32_MAX?32u:(unsigned)__builtin_ctz(~tail);
        uint32_t *p=out+(from-first);
        if(count<=3)for(unsigned i=0;i<count;i++)p[i]=src[from+i];
        else stageColorCopy(p,src+from,count);
        bits&=~(stageColorBits(count)<<from);
    }
}

static bool stageColorPaint(const Draw*d,const C3D_Tex*t,const uint32_t *pal,
                           uint32_t *color,uint32_t *depth,int stride,int xl,int xr,int yt,int yb,
                           float originX,float originY,float ax,float by,unsigned va,
                           uint32_t zValue,bool doTest,bool writeZ,bool writeC,PaintDepth *work){
    /* Called inside the original normal, unrotated, untinted, non-packed,
       non-linear branch. Limit it further to positive 1:1 coordinates on
       the tracked owned target, proven no depth test, no alpha rejection.
       Fades, transforms, partial-alpha colors and any tested draw fall back. */
    const unsigned w=(unsigned)(xr-xl),h=(unsigned)(yb-yt),tw=t->width,th=t->height;
    if(w*h<STAGE_COLOR_MIN_AREA || w<64 || h<32 || stride!=MAX_SCREEN_W ||
       target!=top || target->logicalH!=MAX_SCREEN_H || !color || !depth || color==depth ||
       !work->ranges || doTest || !writeZ || !writeC || !s.depth || s.alpha ||
       (s.zFunc!=GPU_GEQUAL&&s.zFunc!=GPU_ALWAYS) || va!=255 ||
       !paletteBinary || pal!=palette || t->fmt!=GPU_L8 || t->filter!=GPU_NEAREST ||
       !td_current || tw<32 || tw>1024 || (tw&(tw-1u)) || th<8 || th>1024 || (th&(th-1u)) ||
       td_current->raw!=tw*th || td_current->shift<3 || td_current->shift>9 ||
       ax!=d->w || by!=d->h || !(ax>0.f&&ax<=(float)tw&&by>0.f&&by<=(float)th) ||
       !(originX>=0.f&&originX+ax<=(float)tw&&originY>=0.f&&originY+by<=(float)th) ||
       d->cx!=0.f || d->cy!=0.f ||
       !(d->left>=-1024.f&&d->left<=400.f&&d->top>=-1024.f&&d->top<=240.f))
        return false;
    /* All terms are bounded before casts. Half-integer position times a
       bounded integral extent is exact at f32 precision; dividing by
       that identical extent returns the original half-integer. So the old
       X 16.16 step and old floorf Y pick this exact contiguous region. */
    if(originX!=(float)(unsigned)originX || originY!=(float)(unsigned)originY ||
       ax!=(float)(unsigned)ax || by!=(float)(unsigned)by ||
       d->left!=(float)(int)d->left || d->top!=(float)(int)d->top)
        return false;
    const int x0=(int)originX+xl-(int)d->left,y0=(int)originY+yt-(int)d->top;
    if(x0<0||y0<0||(unsigned)x0+w>tw||(unsigned)y0+h>th)return false;
    const unsigned sx=(unsigned)x0,sy=(unsigned)y0,ex=sx+w,ey=sy+h;
    const unsigned txFirst=sx/STAGE_COLOR_TW,txLast=(ex-1u)/STAGE_COLOR_TW;
    const unsigned tyFirst=sy/STAGE_COLOR_TH,tyLast=(ey-1u)/STAGE_COLOR_TH;
    if(txLast-txFirst>=STAGE_COLOR_COLS || tyLast-tyFirst>=STAGE_COLOR_ROWS)return false;

    const uint32_t life=tmnxTdColorCacheLife(td_current);
    if(!life||!stageColorAcquire(life,tw,th,w*h,pal))return false;
    stageColorUsed=true;
    /* Validate/warm *before* touching the destination. A new viewport
       spends at most 32 fills per rendered frame; if any needed tile is
       still missing the whole draw runs its unchanged existing path. */
    for(unsigned ty=tyFirst;ty<=tyLast;ty++)for(unsigned tx=txFirst;tx<=txLast;tx++){
        const unsigned slot=stageColorSlot(tx,ty),key=stageColorKey(tx,ty);
        if(stageColorBank->key[slot]==key)continue;
        if(!stageColorBudget)return false;
        --stageColorBudget;
        stageColorFill(&stageColorBank->tile[slot],td_current,tw,tx,ty);
        stageColorBank->key[slot]=(uint16_t)key;
    }

    for(unsigned ty=tyFirst;ty<=tyLast;ty++){
        const unsigned yBase=ty*STAGE_COLOR_TH;
        const unsigned yFirst=sy>yBase?sy:yBase,yEnd=tmnxZMin(ey,yBase+STAGE_COLOR_TH);
        for(unsigned tx=txFirst;tx<=txLast;tx++){
            const unsigned xBase=tx*STAGE_COLOR_TW;
            const unsigned first=(sx>xBase?sx:xBase)-xBase;
            const unsigned n=tmnxZMin(ex,xBase+STAGE_COLOR_TW)-(xBase+first);
            const uint32_t coverage=stageColorBits(n)<<first;
            const StageColorTile *tile=&stageColorBank->tile[stageColorSlot(tx,ty)];
            const unsigned dstX=(unsigned)xl+(xBase+first-sx);
            for(unsigned y=yFirst;y<yEnd;y++){
                uint32_t *out=color+((unsigned)yt+y-sy)*(unsigned)stride+dstX;
                stageColorBlitRow(out,tile->rgba[y-yBase],first,n,coverage,tile->opaque[y-yBase]);
            }
        }
    }

    /* Transparent pixels still write depth when alpha testing is off.
       Skip physical writes only if every affected tile already proves
       every depth equal to this value; otherwise store the complete rect. */
    work->mayWrite=(work->plan.flags&TMNX_ZWRITE)!=0;
    work->full=work->mayWrite;
    if(work->mayWrite)for(int y=yt;y<yb;y++)stageColorSetDepth(depth+y*stride+xl,zValue,w);
    return true;
}
