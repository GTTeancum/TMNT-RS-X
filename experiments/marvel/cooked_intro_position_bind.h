#ifndef MARVEL_COOKED_INTRO_POSITION_BIND_H
#define MARVEL_COOKED_INTRO_POSITION_BIND_H

#include "cooked_stage01_catalog.h"
#include "cooked_cutscene_actions_live.h"

typedef struct MarvelNYIntroCurveDef {
    MarvelCookedGuid source_guid;
    MarvelNYCutCurveKey keys[2];
    float max_y,min_y,end_offset;
    int32_t post_loop,pre_loop;
    bool path_in_z;
} MarvelNYIntroCurveDef;

/* The exact owned opening CurveObject subtype from the actual cooked catalog.
 * Supports the two Smooth keys / [0,1] / Constant loops / Z path used here,
 * without embedding any key values, tangents or base transforms. */
bool marvel_ny_intro_curve_decode(const MarvelStage01TypedCatalog *,const MarvelStage01TypedActor *,
                                  MarvelNYIntroCurveDef *);

typedef struct MarvelNYIntroObjectState {
    MarvelCookedGuid source_guid;
    MarvelCookedStageType type; /* exact cooked named-room role if present */
    MarvelStage01Id actor,animator,body;
    float position[3];
    bool active,horizontal_flipped,is_player,player_can_do,animated_actor_class;
    MarvelCookedBytes animation_set,current_animation,texture_path;
} MarvelNYIntroObjectState;
typedef struct MarvelNYIntroLiveCurve {
    float position[3],end_offset;
    bool path_in_z;
    /* The actual owned source curve still bound to this World CurveObject.
     * Required so a replacement or removed curve cannot silently sample the
     * original prototype. Provider can return current native live copy. */
    const MarvelNYIntroCurveDef *curve;
} MarvelNYIntroLiveCurve;

typedef struct MarvelNYIntroRefOps {
    void *ctx;
    /* Scene2d.Active and owner.CutscenePlayer.Scene are distinct native guards. */
    bool (*active_scene)(void *,MarvelStage01Id *);
    bool (*owner_scene)(void *,MarvelStage01Id owner,MarvelStage01Id *);
    bool (*use_preview)(void *,MarvelStage01Id cast,bool *);
    /* Actual Scene.GameObject2dList forward order, not sorted GUID registry,
     * visibility set or potentially filtered asset catalog. */
    bool (*scene_object_count)(void *,MarvelStage01Id scene,size_t *);
    bool (*scene_object_at)(void *,MarvelStage01Id scene,size_t,MarvelStage01Id *,MarvelCookedBytes *name);
    bool (*read_object)(void *,MarvelStage01Id,MarvelNYIntroObjectState *);
    bool (*player_count)(void *,size_t *);
    bool (*player_at)(void *,size_t,MarvelStage01Id *info,uint8_t *player_id);
    bool (*scene_current_player)(void *,MarvelStage01Id scene,MarvelStage01Id info,MarvelStage01Id *actor);

    /* Live native setters for scope-position writes; use virtual object
     * Position (including GameCamera2d boundary handling), not body warp. */
    bool (*set_object_position)(void *,MarvelStage01Id,const float [3]);
    bool (*notify_cast_position)(void *,MarvelStage01Id); /* InitialPosition then Position notifications */
    bool (*reset_body_prediction)(void *,MarvelStage01Id);
    bool (*read_curve)(void *,MarvelStage01Id,MarvelNYIntroLiveCurve *);
    /* Install into the already real CurveObject: typed Curve with source
     * keys/loops, then EndOffset and PathInZ in wire order. Storage is stable
     * caller-owned, not a temporary callback pointer. */
    bool (*install_curve)(void *,MarvelStage01Id,const MarvelNYIntroCurveDef *);
} MarvelNYIntroRefOps;

typedef struct MarvelNYIntroBoundCurve {
    MarvelStage01Id actor;
    MarvelNYIntroCurveDef definition;
    bool installed;
} MarvelNYIntroBoundCurve;
bool marvel_ny_intro_install_curve(const MarvelStage01TypedCatalog *,const MarvelStage01TypedActor *,
                                  const MarvelNYIntroRefOps *,MarvelStage01Id,MarvelNYIntroBoundCurve *);

typedef struct MarvelNYIntroBasicCast {
    MarvelStage01Id owner,instance,actor,animator,body;
    MarvelCookedCutsceneCast authored;
    MarvelCookedBytes start_animation,animation_set,texture_path;
    float position[3],start_position[3];
    bool horizontal_flipped,start_horizontal_flipped;
    bool ready,reset_bound;
} MarvelNYIntroBasicCast;

/* Initialize only pos/cache of a true BasicGameObjectCutsceneCast instance,
 * not its base alpha/visibility callbacks or an illustrated AnimationCast. */
bool marvel_ny_intro_basic_cast_prepare(MarvelNYIntroBasicCast *,MarvelStage01Id owner,
                                      MarvelStage01Id instance,const MarvelCookedCutsceneCast *);
/* Invoke after source base Cast.Reset (visibility/offset/alpha). Relinks
 * named scene actors or real current PlayerInfo. No placeholder room object. */
bool marvel_ny_intro_basic_cast_reset(MarvelNYIntroBasicCast *,const MarvelNYIntroRefOps *);
/* Native FindPlayerInfo plus ResolvePlayer. Zero actor/seat are successful
 * observations where source returns null. Does not fabricate guest actors. */
bool marvel_ny_intro_basic_cast_resolve_player(MarvelNYIntroBasicCast *,const MarvelNYIntroRefOps *,
                                              MarvelStage01Id *seat,MarvelStage01Id *actor);
/* Get position is the native CACHE, not a new read of the live object. */
bool marvel_ny_intro_basic_cast_position(const MarvelNYIntroBasicCast *,float out[3]);
bool marvel_ny_intro_basic_cast_set_position(MarvelNYIntroBasicCast *,const MarvelNYIntroRefOps *,const float xyz[3]);
/* Wire to action provider's GetCurve/SampleCurve. Curve coordinates/controls
 * remain from real native actor; the earlier live-action module owns easing
 * and conversion of evaluated Y into the world path coordinates. */
bool marvel_ny_intro_basic_cast_curve(const MarvelNYIntroBasicCast *,const MarvelNYIntroRefOps *,MarvelStage01Id *);
bool marvel_ny_intro_sample_curve(const MarvelNYIntroRefOps *,MarvelStage01Id,float normalized,
                                MarvelNYCutCurve *);

#endif
