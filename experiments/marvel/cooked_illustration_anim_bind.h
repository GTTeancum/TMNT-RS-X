#ifndef MARVEL_COOKED_ILLUSTRATION_ANIM_BIND_H
#define MARVEL_COOKED_ILLUSTRATION_ANIM_BIND_H

#include "cooked_cutscene_actions_live.h"
#include "stock_animation_catalog.h"

typedef struct MarvelNYIllustrationAssetRef {
    MarvelStage01Id id; /* existing native Animator2dData owner */
    MarvelCookedBytes logical_key;
    const MarvelStockAnimCatalog *catalog; /* immutable owned cooked metadata */
} MarvelNYIllustrationAssetRef;

typedef struct MarvelNYIllustrationAnimatorView {
    MarvelStage01Id asset;
    float position[2],rotation,scale;
    int32_t clip,frame,texture_variant,shader_palette;
    uint8_t rgba[4];
    bool finished,hflip,vflip,visible_and_rendered,override_texture;
} MarvelNYIllustrationAnimatorView;

typedef struct MarvelNYIllustrationCast {
    MarvelCookedCutsceneCast authored;
    MarvelStage01Id cast,animator;
    int32_t start_clip;
    bool ready;
} MarvelNYIllustrationCast;
typedef struct MarvelNYIllustrationCastView {
    float alpha,offset[3];
    bool visible,render_flash_texture;
} MarvelNYIllustrationCastView;

typedef struct MarvelNYIllustrationGroup {
    MarvelNYIllustrationCast *casts;
    size_t cast_count,next_cast;
    MarvelStage01Id owner;
    MarvelNYIllustrationAssetRef shared;
    bool ready,failed;
} MarvelNYIllustrationGroup;

typedef struct MarvelNYIllustrationOps {
    void *ctx;
    /* Resolve an already loaded exact typed animation metadata asset; bridge
     * performs no media/texture reads. Each cast reconstructs a distinct
     * native Animator2d instance and holds a reference to that one data owner. */
    bool (*shared_asset)(void *,MarvelCookedBytes exact_key,MarvelNYIllustrationAssetRef *);
    bool (*allocate_cast)(void *,MarvelStage01Id owner,const MarvelCookedCutsceneCast *,MarvelStage01Id *);
    bool (*cast_get)(void *,MarvelStage01Id,MarvelNYIllustrationCastView *);
    bool (*cast_alpha)(void *,MarvelStage01Id,float); /* base alpha setter only */
    bool (*cast_visible)(void *,MarvelStage01Id,bool);
    bool (*cast_offset)(void *,MarvelStage01Id,const float [3]);
    bool (*cast_initial_position)(void *,MarvelStage01Id,const float [3]); /* separate stored property */
    bool (*cast_position_changed)(void *,MarvelStage01Id);
    bool (*allocate_animator)(void *,MarvelStage01Id cast,MarvelStage01Id *animator);
    bool (*animator_audio_messages)(void *,MarvelStage01Id,bool *);
    bool (*set_animator_audio_messages)(void *,MarvelStage01Id,bool);
    /* set AnimationSetPath; SetAnimationData(existing asset,true), not
     * independently allocate, decode, or select start clip. */
    bool (*assign_animator_asset)(void *,MarvelStage01Id,const MarvelNYIllustrationAssetRef *);
    bool (*animator_init)(void *,MarvelStage01Id); /* actual Animator2d.Init */
    bool (*animator_reset)(void *,MarvelStage01Id);
    bool (*bind_start_animation_source)(void *,MarvelStage01Id cast,MarvelStage01Id animator,MarvelCookedBytes);
    bool (*animator_clip)(void *,MarvelStage01Id,int32_t);
    bool (*animator_position)(void *,MarvelStage01Id,const float [2]);
    bool (*animator_hflip)(void *,MarvelStage01Id,bool);
    bool (*animator_get)(void *,MarvelStage01Id,MarvelNYIllustrationAnimatorView *);
    bool (*animator_rgba)(void *,MarvelStage01Id,const uint8_t [4]);
    bool (*animator_tick)(void *,MarvelStage01Id,float);
} MarvelNYIllustrationOps;

/* Prepare alongside the actual typed CutsceneProgram. Only its illustrated
 * AnimationCasts sharing one data file; no basic scene-cast or flash branches.
 * Caller supplies stable cast storage and provider retains owned asset. */
bool marvel_ny_illustration_prepare(MarvelNYIllustrationGroup *,const MarvelNYCutProgram *,MarvelStage01Id owner,
                                  MarvelNYIllustrationCast *,size_t capacity,const MarvelNYIllustrationOps *);
/* Actual Cutscene.Init invokes per-cast hook in wire order. Pass the cast's
 * authored GUID; do not conflate duplicate names, clip indices, or assets. */
bool marvel_ny_illustration_init_cast(MarvelNYIllustrationGroup *,const MarvelNYIllustrationOps *,
                                   const MarvelCookedCutsceneCast *,MarvelStage01Id *cast_id);
bool marvel_ny_illustration_reset_cast(MarvelNYIllustrationGroup *,const MarvelNYIllustrationOps *,MarvelStage01Id);
bool marvel_ny_illustration_get_cast(const MarvelNYIllustrationGroup *,const MarvelNYIllustrationOps *,
                                   MarvelStage01Id,MarvelNYCutView *);
bool marvel_ny_illustration_set_position(MarvelNYIllustrationGroup *,const MarvelNYIllustrationOps *,
                                       MarvelStage01Id,const float [3]);
bool marvel_ny_illustration_set_visible(MarvelNYIllustrationGroup *,const MarvelNYIllustrationOps *,
                                      MarvelStage01Id,bool);
bool marvel_ny_illustration_set_alpha(MarvelNYIllustrationGroup *,const MarvelNYIllustrationOps *,
                                    MarvelStage01Id,float);
bool marvel_ny_illustration_tick_cast(MarvelNYIllustrationGroup *,const MarvelNYIllustrationOps *,MarvelStage01Id,float);

/* Read-only projection of the live originals. No render/API calls, texture
 * loads, state writes, sorting, or animation advancement. The consumer can
 * later submit the descriptors in the returned authored order, if authorized. */
typedef struct MarvelNYIllustrationDrawMeta {
    size_t cast_ordinal,texture_slot;
    MarvelStage01Id cast,animator,asset;
    int32_t clip,frame,shader_palette;
    MarvelCookedBytes texture_filename;
    MarvelCookedRect atlas_rect;
    float position[2],origin[2],depth,scale,rotation;
    uint8_t rgba[4],sprite_effects; /* ordinary FNA H=1,V=2 */
} MarvelNYIllustrationDrawMeta;

bool marvel_ny_illustration_draw_metadata(const MarvelNYIllustrationGroup *,const MarvelNYIllustrationOps *,
                    const float context_origin[3],const float render_offset[2],float depth,
                    MarvelNYIllustrationDrawMeta *,size_t capacity,size_t *count);
#endif
