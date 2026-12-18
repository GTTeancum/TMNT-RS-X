#ifndef OPENING_NXDK_SHADER_ADMISSION_H
#define OPENING_NXDK_SHADER_ADMISSION_H
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

/* Distinguish resolved lookup/operand availability from full material
 * qualification. Exact is not inferred from effect type or the NV2A feature list. */
typedef enum {
    MNXS_UNSUPPORTED = 0,
    MNXS_SIMPLE_CONTRACT,
    MNXS_INDEXED_CONTRACT
} MnxsContract;
typedef struct {
    bool projected_point_clamp_stock;
    bool actual_palette_red_u_live_center_v_stock;
    bool postmultiply_cutoff_stock;
    bool vertex_and_sample_modulation_stock;
    bool premul_blend_and_depth_interactions_stock;
    bool targets_and_visibility_stock;
} MnxsBackendQualification;
static inline bool mnxs_can_submit_exact(MnxsContract shader,
                                        const MnxsBackendQualification *q)
{
    return q && (shader==MNXS_SIMPLE_CONTRACT || shader==MNXS_INDEXED_CONTRACT)
        && q->projected_point_clamp_stock
        && (shader!=MNXS_INDEXED_CONTRACT ||
            q->actual_palette_red_u_live_center_v_stock)
        && q->postmultiply_cutoff_stock && q->vertex_and_sample_modulation_stock
        && q->premul_blend_and_depth_interactions_stock && q->targets_and_visibility_stock;
}

/* The ordinary native material implementation has no full qualification yet.
 * There is intentionally no alpha-ref fallback or register write in this file. */
static inline MnxsBackendQualification mnxs_pinned_default_qualification(void)
{
    return (MnxsBackendQualification){0};
}

typedef struct { float r,g,b,a; } MnxsRgba;
typedef bool (*MnxsStockPointFetch)(void *ctx, uintptr_t resource,
                                   float u, float v, MnxsRgba *sample);
typedef enum { MNXS_FRAGMENT_UNSUPPORTED=0, MNXS_FRAGMENT_DISCARD,
               MNXS_FRAGMENT_SURVIVE } MnxsFragmentResult;

/* Scope: stock non-sRGB Simple/Indexed pixel math only. Caller provides real
 * interpolated vertex output (already VS-modulated), normalized UVs, real
 * stage resources and true LOD0 PointClamp. No blend, depth or writes here.
 * Discard must change neither RGBA nor Z/stencil in the caller. */
static inline MnxsFragmentResult mnxs_stock_fragment(
    void *ctx, MnxsStockPointFetch fetch, MnxsContract shader,
    uintptr_t atlas, uintptr_t palette, unsigned row, unsigned height,
    float atlas_u, float atlas_v, MnxsRgba vertex_out, MnxsRgba *out)
{
    MnxsRgba tex;
    if (!fetch || !out || !atlas || !isfinite(atlas_u) || !isfinite(atlas_v)
        || (shader!=MNXS_SIMPLE_CONTRACT && shader!=MNXS_INDEXED_CONTRACT))
        return MNXS_FRAGMENT_UNSUPPORTED;
    if (shader==MNXS_INDEXED_CONTRACT && (!palette || !height || row>=height))
        return MNXS_FRAGMENT_UNSUPPORTED;
    if (!fetch(ctx,atlas,atlas_u,atlas_v,&tex))
        return MNXS_FRAGMENT_UNSUPPORTED;
    if (shader==MNXS_INDEXED_CONTRACT) {
        const float palette_u=tex.r;
        const float palette_v=((float)row+0.5f)/(float)height;
        if (!isfinite(palette_u) || !fetch(ctx,palette,palette_u,palette_v,&tex))
            return MNXS_FRAGMENT_UNSUPPORTED;
    }
    /* Force storage of the binary32 product even on i386 x87. Do not compile
     * the reference with fast-math or permit using unrounded intermediates. */
    const volatile float a=tex.a*vertex_out.a;
    if (!isfinite(a)) return MNXS_FRAGMENT_UNSUPPORTED;
    if (a<0.0015f) return MNXS_FRAGMENT_DISCARD;
    *out=(MnxsRgba){tex.r*vertex_out.r,tex.g*vertex_out.g,tex.b*vertex_out.b,a};
    return MNXS_FRAGMENT_SURVIVE;
}

/* Optional categorical witness, strictly for two genuine UNORM8 operands
 * with shader-effective tint already resolved. No 8-bit final-alpha rounding.
 * Threshold times 255^2 is between 97 and 98, far from either binary32
 * rounding error. Do not use this for fractional/custom shader tint. */
static inline bool mnxs_stock_cutout_two_unorm8(uint8_t sample_a,
                                                uint8_t effective_a)
{
    return (uint32_t)sample_a*(uint32_t)effective_a >= 98u;
}
#endif
