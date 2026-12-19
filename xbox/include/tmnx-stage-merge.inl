/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Opt-in exact finite-key fast path for the original Stage draw queue.
 * DrawItem and the unchanged fallback are defined before this include.
 * The caller owns two non-overlapping n-item buffers as before. */
/* NXDK's double isfinite macro calls the separate x87 classifier. On
 * Clang, keep the same predicate without requiring that libc call. */
static inline bool tmnxStageKeyIsFinite(double key)
{
#if defined(__clang__)
    return __builtin_isfinite(key);
#else
    return isfinite(key);
#endif
}

static bool tmnxStageMergeFinite(DrawItem *items, DrawItem *scratch, uint32_t n)
{
    if (n < 2) return true;
    if (n > 8192u) return false;
    bool ordered = true;
    double prev = items[0].key;
    if (!tmnxStageKeyIsFinite(prev)) return false;
    for (uint32_t i=1; i<n; ++i) {
        const double next = items[i].key;
        if (!tmnxStageKeyIsFinite(next)) return false;
        if (next < prev) ordered = false;
        prev = next;
    }
    if (ordered) return true;

    DrawItem *from=items, *to=scratch;
    for (uint32_t width=1; width<n; width*=2u) {
        const uint32_t span=2u*width;
        for (uint32_t lo=0; lo<n; lo+=span) {
            uint32_t mid=lo+width<n?lo+width:n;
            uint32_t hi=lo+span<n?lo+span:n;
            /* Boundary checks are valid because each input run was sorted
             * on the prior pass. Strict reverse check is essential for ties. */
            if (mid==hi || !(from[mid].key < from[mid-1].key)) {
                memcpy(to+lo,from+lo,(size_t)(hi-lo)*sizeof(*to));
                continue;
            }
            if (from[hi-1].key < from[lo].key) {
                memcpy(to+lo,from+mid,(size_t)(hi-mid)*sizeof(*to));
                memcpy(to+lo+hi-mid,from+lo,(size_t)(mid-lo)*sizeof(*to));
                continue;
            }
            uint32_t a=lo,b=mid,o=lo;
            while (a<mid && b<hi)
                to[o++] = from[b].key < from[a].key ? from[b++] : from[a++];
            if (a<mid) memcpy(to+o,from+a,(size_t)(mid-a)*sizeof(*to));
            else if (b<hi) memcpy(to+o,from+b,(size_t)(hi-b)*sizeof(*to));
        }
        DrawItem *tmp=from;from=to;to=tmp;
    }
    if (from!=items) memcpy(items,from,(size_t)n*sizeof(*items));
    return true;
}
