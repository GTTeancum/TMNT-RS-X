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
