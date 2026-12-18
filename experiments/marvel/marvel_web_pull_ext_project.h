#ifndef MARVEL_WEB_PULL_EXT_PROJECT_H
#define MARVEL_WEB_PULL_EXT_PROJECT_H
#include "marvel_web_pull_ext_records.h"
#include "marvel_extension_project.h"
#include "stock_animation_catalog.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

/* Produced only when MarvelAnimationBinding.TryResolve succeeds on the two
 * actual typed refs in idle/grazed order and the full packed ordinal proof.
 * Provenance strings/typed refs survive marshaling verbatim. */
typedef struct {
    MarvelCookedBytes authored_set_identity, packed_source_set_identity;
    MarvelCookedBytes authored_rope_key, typed_idle_id, typed_grazed_id;
    uint32_t verified_row_count;
    int32_t idle_index, grazed_index;
} MarvelWebPullClipProofPrep;

typedef struct {
    MarvelCookedGuid authored_object_id;
    MarvelCookedBytes source_container, rope_set_key, anchor_name, tip_idle_id, tip_grazed_id;
    uint32_t source_row, owner_kind;
    bool actual_can_activate;
    const MarvelWebPullClipProofPrep *clip_proof; /* NULL retains metadata-only, not bound */
} MarvelWebPullOwnerPrep; /* populated only by accepted typed owner mapping */

typedef struct {
    uint32_t texture_first,palette_first,clip_first,frame_first;
    MarvelExtText *textures,*palettes;
    MarvelExtWebPullClip *clips;
    MarvelExtWebPullFrame *frames;
    size_t texture_cap,palette_cap,clip_cap,frame_cap;
} MarvelWebPullTablesPrep;

static inline bool marvel_web_ext_text(MarvelExtIntern intern, void *ctx,
    MarvelCookedBytes src, MarvelExtText *out)
{
    if (!src.size) { *out=(MarvelExtText){0}; return true; }
    return src.data && src.size <= UINT32_MAX && intern(ctx,src.data,src.size,out) &&
           out->length == src.size && out->length <= UINT32_MAX-out->offset;
}

static inline bool marvel_web_ext_rows(uint32_t first,size_t count,MarvelExtRows *out)
{
    if (count > UINT32_MAX-first) return false;
    *out=(MarvelExtRows){first,(uint32_t)count};
    return true;
}

static inline bool marvel_web_ext_same_bytes(MarvelCookedBytes a,MarvelCookedBytes b)
{
    return a.size==b.size && (!a.size || (a.data && b.data && !memcmp(a.data,b.data,a.size)));
}

static inline bool marvel_web_ext_bound_index(MarvelCookedBytes id,int32_t ix,uint32_t count)
{
    return id.size ? ix>=0 && (uint32_t)ix<count : ix==-1;
}

static inline bool marvel_web_project_owner(const MarvelWebPullOwnerPrep *src,MarvelExtIntern intern,
    void *ctx,MarvelExtWebPullOwner *out)
{
    if (!src || !src->source_container.size || !intern || !out ||
        (src->owner_kind != MARVEL_EXT_WEB_USING_PLAYER &&
         src->owner_kind != MARVEL_EXT_WEB_COSMIC_GHOST_RIDER)) return false;
    MarvelExtWebPullOwner v={.source_row=src->source_row,.owner_kind=src->owner_kind,
        .can_activate=src->actual_can_activate,.resolved_idle_clip=-1,.resolved_grazed_clip=-1};
    memcpy(v.authored_object_id.bytes,src->authored_object_id.identity,sizeof v.authored_object_id.bytes);
    if (!marvel_web_ext_text(intern,ctx,src->source_container,&v.source_container) ||
        !marvel_web_ext_text(intern,ctx,src->rope_set_key,&v.rope_set_key) ||
        !marvel_web_ext_text(intern,ctx,src->anchor_name,&v.anchor_name) ||
        !marvel_web_ext_text(intern,ctx,src->tip_idle_id,&v.tip_idle_id) ||
        !marvel_web_ext_text(intern,ctx,src->tip_grazed_id,&v.tip_grazed_id)) return false;
    const MarvelWebPullClipProofPrep *proof=src->clip_proof;
    if (proof) {
        if (!proof->authored_set_identity.size || !src->rope_set_key.size ||
            !marvel_web_ext_same_bytes(proof->authored_set_identity,proof->packed_source_set_identity) ||
            !marvel_web_ext_same_bytes(proof->authored_rope_key,src->rope_set_key) ||
            !marvel_web_ext_same_bytes(proof->typed_idle_id,src->tip_idle_id) ||
            !marvel_web_ext_same_bytes(proof->typed_grazed_id,src->tip_grazed_id) ||
            !marvel_web_ext_bound_index(src->tip_idle_id,proof->idle_index,proof->verified_row_count) ||
            !marvel_web_ext_bound_index(src->tip_grazed_id,proof->grazed_index,proof->verified_row_count) ||
            !marvel_web_ext_text(intern,ctx,proof->authored_set_identity,&v.authored_set_identity) ||
            !marvel_web_ext_text(intern,ctx,proof->packed_source_set_identity,&v.packed_source_set_identity)) return false;
        v.clip_binding_verified=1;
        v.verified_clip_count=proof->verified_row_count;
        v.resolved_idle_clip=proof->idle_index;
        v.resolved_grazed_clip=proof->grazed_index;
    }
    *out=v;
    return true;
}

/* Caller proves this typed catalog was resolved from source_set_key, and all
 * destination spans are disjoint scratch areas for this selected set. */
static inline bool marvel_web_project_set(MarvelCookedBytes source_set_key,
    MarvelCookedBytes authored_asset_identity,const MarvelStockAnimCatalog *src,const MarvelWebPullTablesPrep *t,
    MarvelExtIntern intern,void *ctx,MarvelExtWebPullSet *out)
{
    if (!source_set_key.size || !authored_asset_identity.size || !src || !t || !intern || !out ||
        src->ntextures != src->meta.texture_count || src->npalettes != src->meta.palette_count ||
        src->nclips != src->meta.clips ||
        src->ntextures > t->texture_cap || src->npalettes > t->palette_cap ||
        src->nclips > t->clip_cap || src->nframes > t->frame_cap ||
        (src->ntextures && (!src->textures || !t->textures)) ||
        (src->npalettes && (!src->palettes || !t->palettes)) ||
        (src->nclips && (!src->clips || !t->clips)) ||
        (src->nframes && (!src->frames || !t->frames))) return false;
    MarvelExtWebPullSet v={.base_texture_count=src->meta.base_texture_count};
    MarvelExtRows frame_table;
    if (!marvel_web_ext_rows(t->texture_first,src->ntextures,&v.texture_names) ||
        !marvel_web_ext_rows(t->palette_first,src->npalettes,&v.palette_names) ||
        !marvel_web_ext_rows(t->clip_first,src->nclips,&v.clips) ||
        !marvel_web_ext_rows(t->frame_first,src->nframes,&frame_table)) return false;
    size_t seen=0;
    for (size_t i=0;i<src->nclips;++i) {
        const MarvelStockAnimClipRecord *clip=&src->clips[i];
        if (clip->first_frame != seen || clip->value.frame_count > src->nframes-seen)
            return false;
        seen+=clip->value.frame_count;
    }
    if (seen != src->nframes) return false;
    for (size_t i=0;i<src->nframes;++i)
        if (!isfinite(src->frames[i].value.x) || !isfinite(src->frames[i].value.y)) return false;
    if (!marvel_web_ext_text(intern,ctx,source_set_key,&v.source_set_key) ||
        !marvel_web_ext_text(intern,ctx,authored_asset_identity,&v.authored_asset_identity) ||
        !marvel_web_ext_text(intern,ctx,src->meta.shader_palette,&v.shader_palette_file)) return false;
    for (size_t i=0;i<src->ntextures;++i)
        if (!marvel_web_ext_text(intern,ctx,src->textures[i],&t->textures[i])) return false;
    for (size_t i=0;i<src->npalettes;++i)
        if (!marvel_web_ext_text(intern,ctx,src->palettes[i],&t->palettes[i])) return false;
    for (size_t i=0;i<src->nclips;++i) {
        const MarvelStockAnimClipRecord *clip=&src->clips[i];
        MarvelExtWebPullClip row;
        if (!marvel_web_ext_rows(t->frame_first+(uint32_t)clip->first_frame,
                                 clip->value.frame_count,&row.frames) ||
            !marvel_web_ext_text(intern,ctx,clip->value.name,&row.name)) return false;
        t->clips[i]=row;
    }
    for (size_t i=0;i<src->nframes;++i) {
        const MarvelCookedFrame *f=&src->frames[i].value;
        t->frames[i]=(MarvelExtWebPullFrame){.source_x=f->atlas_rect.x,.source_y=f->atlas_rect.y,
            .source_w=f->atlas_rect.w,.source_h=f->atlas_rect.h,
            .authored_x=f->x,.authored_y=f->y,.texture_id=f->texture_id};
    }
    *out=v;
    return true;
}
#endif
