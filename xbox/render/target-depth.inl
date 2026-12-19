/* Depth comparisons are redundant when a global, conservative upper
 * bound proves existing GEQUAL/GREATER accepts every destination.
 * No write is removed or reordered. Scratch is four tiny records.
 *
 * Ownership: this software adapter writes depth only in paint and
 * C2D_TargetClear. Externally sourced/initialized targets are unknown.
 * If any additional depth producer is added it MUST invalidate this
 * hint before handing the same target back to paint.
 */
typedef struct {
    const C3D_RenderTarget *target;
    const void *store;
    uint32_t maximum;
} WholeDepth;
static WholeDepth wholeDepth[4];

static inline WholeDepth *boundFind(const C3D_RenderTarget *t){
    for(unsigned i=0;i<4;i++)
        if(wholeDepth[i].target==t&&wholeDepth[i].store==t->depth)return wholeDepth+i;
    return NULL;
}
static inline void boundInvalidate(const C3D_RenderTarget *t){
    if(!t)return;
    for(unsigned i=0;i<4;i++)if(wholeDepth[i].target==t)wholeDepth[i]=(WholeDepth){0};
}
static inline void boundCleared(const C3D_RenderTarget *t){
    if(!t||!t->depth)return;
    boundInvalidate(t);
    for(unsigned i=0;i<4;i++)if(!wholeDepth[i].target){
        wholeDepth[i]=(WholeDepth){t,t->depth,0};break;
    }
}
#ifdef TMNX_BOUND_REPORT
static unsigned counters[15][2];
static void boundObserve(unsigned fmt,unsigned clipped) {
    if(fmt>14)fmt=14;
    counters[fmt][0]++;
    counters[fmt][1]+=clipped;
}
#endif
static inline bool boundCheck(const C3D_RenderTarget *t,uint32_t vDepth,bool writeZ,bool doTest) {
    if(!writeZ&&!doTest)return doTest;
    WholeDepth *b=boundFind(t);
    if(!b)return doTest;
    if(doTest){
        if(s.zFunc==GPU_GEQUAL)doTest=vDepth<b->maximum;
        else if(s.zFunc==GPU_GREATER)doTest=vDepth<=b->maximum;
    }
    /* Only raise, even if a draw might actually fail alpha or entirely
       overwrite. This may leave avoidable compares, never lies. */
    if(writeZ&&vDepth>b->maximum)b->maximum=vDepth;
    return doTest;
}

#ifdef TMNX_TILE_DEPTH
typedef struct {
    TmnxDepthRanges *ranges;
    TmnxZRect clip;
    TmnxZPlan plan;
    TmnxZMode mode;
    uint32_t value;
    bool mayWrite,full,handled;
} PaintDepth;

/* Only the stock-size top target is tracked. Offscreen targets are not
 * accidentally adopted and cannot invalidate a live top target on switch. */
static inline void tileDepthCleared(const C3D_RenderTarget *t){
    if(t&&t==top)tmnxZCleared(&tileDepth,t,t->depth,(unsigned)t->logicalW,(unsigned)t->logicalH);
}
static inline bool tileDepthMatches(const C3D_RenderTarget *t){
    return t&&tmnxZMatches(&tileDepth,t,t->depth,(unsigned)t->logicalW,(unsigned)t->logicalH);
}
static inline unsigned tileDepthBegin(PaintDepth *d,const C3D_RenderTarget *t,TmnxZRect clip,
                                      uint32_t value,bool test,bool write){
    const unsigned old=(test?TMNX_ZTEST:0u)|(write?TMNX_ZWRITE:0u);
    if(!tileDepthMatches(t)||!old)return old;
    const TmnxZMode mode=!test?TMNX_ZALWAYS:s.zFunc==GPU_GEQUAL?TMNX_ZGE:
                                          s.zFunc==GPU_GREATER?TMNX_ZGT:TMNX_ZUNKNOWN;
    *d=(PaintDepth){.ranges=&tileDepth,.clip=clip,.mode=mode,.value=value,.mayWrite=write};
    d->plan=tmnxZPlan(&tileDepth,clip,value,mode,write);
    return d->plan.flags;
}
static inline void tileDepthFinish(const PaintDepth *d){
    if(d->ranges&&d->mayWrite&&!d->handled)
        tmnxZRecord(d->ranges,d->clip,d->value,d->full);
}
#endif
