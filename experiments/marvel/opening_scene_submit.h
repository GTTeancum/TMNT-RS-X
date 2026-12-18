#ifndef OPENING_SCENE_SUBMIT_H
#define OPENING_SCENE_SUBMIT_H
#include "cooked_ground_draw_bind.h"
#include "opening_catalog_sprite_bind.h"
#include "opening_light_particle_runtime.h"
#include "opening_hud_receipts.h"

typedef struct { int32_t x,y,w,h; } MosRect;
typedef struct { uintptr_t target,projection; MosRect viewport; McsColor clear; } MosSaved;
typedef struct { bool enabled; McsColor rgba; } MosTint;
typedef struct { uintptr_t program,data; } MosShader;
typedef struct {
    uintptr_t world,hud,wipe,shadow,projection;
    MosRect viewport,output_view;
    MtcCamera actual_camera;
    float shake_x,shake_y;
} MosCamera;
typedef enum {
    MOS_WRAP_CAMERA_HUD, MOS_VISIT_OVERLAY, MOS_CAMERA_HUD,
    MOS_MAIN_HUD_FOR_CAMERA, MOS_CAMERA_WIPE, MOS_CONTEXT,
    MOS_UNDER_GAME, MOS_CAMERA_GRID, MOS_GLOBAL_HUD
} MosHook;
typedef enum { MOS_OVER_WORLD,MOS_OVER_HUD,MOS_OVER_WIPE } MosOutput;
typedef enum { MOS_GROUND,MOS_PLAYER_OR_NPC,MOS_LIGHT_OWNER,MOS_OTHER_GENUINE } MosKind;
typedef struct {
    MosKind kind;
    uintptr_t live_object;
    MosTint tint;
    bool can_flat;
    float actual_rank,actual_flat_rank;
    const MlpOwner *light; /* one validated ParticleSystem in this project */
} MosSub;
typedef enum { MOS_FLAT,MOS_NORMAL,MOS_SHADOW_MARKER } MosItemKind;
typedef struct {
    MosItemKind type;
    MosSub sub;
    float rank;
    size_t ordinal;
    unsigned particle;
} MosQueueItem;
typedef struct {
    float x,y,w,h;
    uintptr_t target;
    MosOutput output;
} MosQuad;
typedef enum {
    MOS_REJECTED,MOS_WORLD,MOS_SHADOW,MOS_HUD_TARGET,MOS_WIPE_TARGET,MOS_OUTPUT,
    MOS_COMMANDS_COMPLETE
} MosPhase;

typedef struct {
    void *ctx;
    bool (*capture_entry)(void *,MosSaved *);
    bool (*end_batch)(void *,bool detach_target);
    bool (*start_camera)(void *,unsigned single_camera_player_selector,MosCamera *);
    bool (*bind_target)(void *,uintptr_t target,uintptr_t projection);
    bool (*clear_color)(void *,McsColor);
    bool (*forced_tint)(void *,MosTint);
    bool (*begin_batch)(void *,bool clear,float position_x,float position_y,MosRect,
                        float scale,bool depth,MosShader); /* {0} uses real default effect */
    bool (*set_offset)(void *,float,float);
    bool (*button_flash_disabled)(void *,bool);
    /* From actual admitted GameObjectLayer registration in exact yield order,
     * not arbitrary object IDs/fixtures; source TileLayer handled separately. */
    bool (*sublayers_count)(void *,size_t *);
    bool (*sublayer)(void *,size_t,MosSub *);
    /* Actual Character/Basic Render hooks surrounding the primary body.
     * Includes any admitted rear/front equipment, trails or flash delegates;
     * ordinary no-op classes still report the successful authentic hook. */
    bool (*actor_before_primary)(void *,uintptr_t,float);
    bool (*sample_body)(void *,uintptr_t,uint64_t,float,McsAnimatorView *);
    bool (*actor_after_primary)(void *,uintptr_t,float);
    /* True means actual flat hook ran, even if native class returns no art. */
    bool (*draw_flat)(void *,uintptr_t,float);
    bool (*other_native_normal)(void *,uintptr_t,float);
    /* Actual blob plan can emit multiple independent equipment/base candidates.
     * Source shadow gate is evaluated by this provider, not by body visibility. */
    bool (*shadow_count)(void *,uintptr_t,size_t *);
    bool (*shadow_blob)(void *,uintptr_t,size_t,uint64_t,float,McsAnimatorView *);
    bool (*shadow_push_current_camera)(void *,uintptr_t shadow_target);
    bool (*shadow_pop_prior_world_preserving_contents)(void *);
    bool (*draw_shadow_mask_at_camera)(void *,uintptr_t,float,float,float,McsColor);
    /* Confirm both exact owned catalog and actual active normal Simple program. */
    bool (*light_catalog)(void *,const char *,const MarvelStockAnimCatalog **,MarvelCookedBytes *,bool *);
    bool (*hook)(void *,MosHook);
    bool (*set_shader_white)(void *,MosShader);
    bool (*capture_total_scale)(void *,float *); /* live renderer, per Begin */
    bool (*draw_full_target_quad)(void *,const MosQuad *);
    bool (*font_draw)(void *,const MhdTextDraw *);
    /* Local repair after failure, not a claim draw succeeded; rollback of
     * already submitted commands is not assumed. */
    void (*abort_restore)(void *,const MosSaved *,MosPhase);
    McsOps sprites;
} MosOps;

typedef struct {
    uint64_t epoch;
    unsigned actual_camera_count,max_players_selector;
    bool noneditor,active_camera,hide_overlay,hide_hud,hud_present,hud_should_update_time;
    unsigned cheat8; /* native nonnegative branch */
    float scene_x,scene_y,shadow_marker_rank,light_base_rank,rank_step,playfield_height;
    McsColor background;
    MosTint scene_tint,ground_tint;
    MosShader main_out,hud_out,wipe_out;
    uintptr_t alpha_mask_texture; /* exact live guard; backend holds real mask and invert */
    MtcLayer ground,collision;
    MarvelCookedGroundDraw *ground_resource;
    const MhdDamageDisplay *damage;
    bool camera_must_frame_actor;
    unsigned camera_actor_player_id;
    const unsigned *live_players; size_t live_player_count;
} MosOpening;

static inline int mos_compare_item(const void *pa,const void *pb)
{
    const MosQueueItem *a=pa,*b=pb;
    if (a->rank>b->rank) return -1;
    if (a->rank<b->rank) return 1;
    return a->ordinal<b->ordinal ? -1 : a->ordinal>b->ordinal;
}
static inline bool mos_push(MosQueueItem *q,size_t cap,size_t *n,
    MosItemKind k,MosSub row,float rank,unsigned p)
{
    if (*n>=cap||!isfinite(rank)) return false;
    q[*n]=(MosQueueItem){.type=k,.sub=row,.rank=rank,.ordinal=*n,.particle=p};
    ++*n; return true;
}
static inline bool mos_collect(const MosOpening *s,const MosOps *o,
    MosQueueItem *q,size_t cap,size_t *out)
{
    size_t n=0,rows=0;
    if (!o->sublayers_count(o->ctx,&rows)||rows>cap) return false;
    if (!mos_push(q,cap,&n,MOS_NORMAL,
        (MosSub){.kind=MOS_GROUND,.tint=s->ground_tint},s->ground.priority,0)) return false;
    for (size_t i=0;i<rows;++i) {
        MosSub sub;
        if (!o->sublayer(o->ctx,i,&sub)||!sub.live_object||
            sub.kind<MOS_PLAYER_OR_NPC||sub.kind>MOS_OTHER_GENUINE) return false;
        if (sub.kind==MOS_LIGHT_OWNER) {
            if (!sub.light||sub.light->poisoned||sub.light->count>MLP_OWNER_MAX) return false;
            /* Registry provider emits owner-self as its own genuine row if
             * it has a native hook; this row is the owner's particle children. */
            for (unsigned p=0;p<sub.light->count;++p) {
                MlpDrawIdentity id;
                float rank,ratio;
                if (!mlp_draw_identity(sub.light,p,&id)||
                    !mcs_stock_depth(s->light_base_rank,s->rank_step,id.world_y,
                       s->playfield_height,true,false,false,&rank,&ratio)||
                    !mos_push(q,cap,&n,MOS_NORMAL,sub,rank,p)) return false;
            }
            continue;
        }
        if (sub.can_flat&&!mos_push(q,cap,&n,MOS_FLAT,sub,sub.actual_flat_rank,0)) return false;
        if (!mos_push(q,cap,&n,MOS_NORMAL,sub,sub.actual_rank,0)) return false;
    }
    if (!mos_push(q,cap,&n,MOS_SHADOW_MARKER,(MosSub){0},s->shadow_marker_rank,0)) return false;
    qsort(q,n,sizeof *q,mos_compare_item); /* strict unique ordinal makes ties stable */
    *out=n; return true;
}
static inline bool mos_draw_light(const MosOpening *s,const MosOps *o,const MosQueueItem *item)
{
    MlpDrawIdentity id;
    MarvelCookedBytes dir;
    const MarvelStockAnimCatalog *cat;
    bool actual_simple;
    if (!mlp_draw_identity(item->sub.light,item->particle,&id)||
        !o->light_catalog(o->ctx,id.animation_path,&cat,&dir,&actual_simple)||!cat||!actual_simple||
        cat->meta.shader_palette.size||id.frame>INT32_MAX) return false;
    MarvelCookedBytes name={(const uint8_t *)id.idle_clip,strlen(id.idle_clip)};
    int32_t clip;
    if (!marvel_stock_animation_lookup(cat,name,&clip)||clip<0||
        !marvel_stock_animation_frame(cat,clip,(int32_t)id.frame)) return false;
    const MarvelStockAnimator a={.clip=clip,.frame=(int32_t)id.frame,.has_data=true,.visible=true};
    const McsAnimatorView v={
        .catalog=cat,.animator=&a,.exact_owner_set_directory=dir,.sampled_epoch=s->epoch,
        .role=MCS_BODY,.actual_render_admission=true,.scoped_ordinary_branch=true,
        .hflip=id.flipped,.actual_live_shader_supported=actual_simple,.texture_variant=0,
        .anchor_x=id.x,.anchor_y=id.y,.scale=id.scale,.rotation=id.radians,
        .priority=item->rank,.raw_anim_color={255,255,255,255}
    };
    return mcs_submit_catalog_sprite(&v,s->epoch,&o->sprites)!=MCS_ERROR;
}
static inline bool mos_shadow_mask(const MosOpening *s,const MosOps *o,const MosCamera *c,
    MosQueueItem *q,size_t n,float rank)
{
    if (!o->clear_color(o->ctx,(McsColor){0,0,0,0})||
        !o->shadow_push_current_camera(o->ctx,c->shadow)) return false;
    bool okay=true;
    for (size_t i=0;i<n&&okay;++i) {
        if (q[i].type!=MOS_FLAT) continue;
        size_t parts;
        if (!o->shadow_count(o->ctx,q[i].sub.live_object,&parts)||parts>32) { okay=false; break; }
        for (size_t j=0;j<parts&&okay;++j) {
            McsAnimatorView v;
            okay=o->shadow_blob(o->ctx,q[i].sub.live_object,j,s->epoch,q[i].rank,&v)&&
                v.role==MCS_SHADOW_BLOB&&
                mcs_submit_catalog_sprite(&v,s->epoch,&o->sprites)!=MCS_ERROR;
        }
    }
    bool popped=o->shadow_pop_prior_world_preserving_contents(o->ctx);
    bool clear_restored=o->clear_color(o->ctx,s->background);
    return okay&&popped&&clear_restored&&o->draw_shadow_mask_at_camera(o->ctx,c->shadow,
        c->actual_camera.x,c->actual_camera.y,rank,(McsColor){255,255,255,191});
}
static inline bool mos_quad(const MosOps *o,const MosCamera *c,MosOutput output,uintptr_t target)
{
    float scale;
    if (!o->capture_total_scale(o->ctx,&scale)||!isfinite(scale)||scale<=0.0f) return false;
    MosRect v=c->output_view;
    float w=(float)v.w,h=(float)v.h;
    if (output!=MOS_OVER_WORLD) { w=w+scale-1.0f; h=h+scale-1.0f; }
    MosQuad quad={(float)v.x/scale,(float)v.y/scale,w/scale,h/scale,target,output};
    return isfinite(quad.w)&&isfinite(quad.h)&&o->draw_full_target_quad(o->ctx,&quad);
}
static inline bool mos_bound_ops(const MosOps *o)
{
    return o&&o->capture_entry&&o->end_batch&&o->start_camera&&o->bind_target&&o->clear_color&&
        o->forced_tint&&o->begin_batch&&o->set_offset&&o->button_flash_disabled&&
        o->sublayers_count&&o->sublayer&&o->actor_before_primary&&o->sample_body&&
        o->actor_after_primary&&o->draw_flat&&o->other_native_normal&&
        o->shadow_count&&o->shadow_blob&&o->shadow_push_current_camera&&
        o->shadow_pop_prior_world_preserving_contents&&o->draw_shadow_mask_at_camera&&
        o->light_catalog&&o->hook&&o->set_shader_white&&o->capture_total_scale&&
        o->draw_full_target_quad&&o->font_draw&&o->abort_restore;
}

/* The single render entrypoint. Does not set gameplay time or draw camera
 * state from guesses. Caller pins object/catalog lifetimes and callbacks
 * for this actual epoch and supplies scratch q; only this owner sorts it. */
static inline MosPhase mos_submit_opening_scene(const MosOpening *s,const MosOps *o,
    MosQueueItem *q,size_t cap)
{
    if (!s||!mos_bound_ops(o)||!q||cap<2||!s->epoch||!s->noneditor||
        s->actual_camera_count!=1||!s->active_camera||!s->ground_resource||
        !s->damage||!s->main_out.program||!s->main_out.data||
        !s->collision.collision_layer||!s->collision.hidden||
        s->live_player_count>4||(s->live_player_count&&!s->live_players)||
        !mtc_canonical_ground(&s->ground,&s->ground_resource->base_atlas))
        return MOS_REJECTED;
    MosSaved old;
    MosCamera c;
    if (!o->capture_entry(o->ctx,&old)) return MOS_REJECTED;
    MosPhase phase=MOS_WORLD;
    McsColor transparent={0,0,0,0};
    MosShader def={0};
    size_t count;
    MtcTileOps ground;
    if (!o->end_batch(o->ctx,false)||!o->button_flash_disabled(o->ctx,false)||
        !o->clear_color(o->ctx,s->background)||!o->forced_tint(o->ctx,s->scene_tint)||
        !o->start_camera(o->ctx,s->max_players_selector,&c)) goto fail;
    float zoom=c.actual_camera.zoom;
    if (!c.world||!c.hud||!c.wipe||!c.shadow||!c.projection||
        c.world==c.hud||c.world==c.wipe||c.world==c.shadow||c.hud==c.wipe||
        c.hud==c.shadow||c.wipe==c.shadow||c.world==old.target||c.hud==old.target||
        c.wipe==old.target||c.shadow==old.target||c.viewport.w<=0||c.viewport.h<=0||
        c.output_view.w<=0||c.output_view.h<=0||!isfinite(zoom)||zoom<=0.0f||
        !isfinite(c.actual_camera.x)||!isfinite(c.actual_camera.y)||
        !isfinite(s->scene_x+c.shake_x)||!isfinite(s->scene_y+c.shake_y)) goto fail;
    float wx=-floorf(c.actual_camera.x),wy=-floorf(c.actual_camera.y),scale=1.0f/zoom;
    if (!isfinite(scale)||!marvel_cooked_ground_draw_ops(s->ground_resource,&ground)||
        !o->bind_target(o->ctx,c.world,c.projection)||
        !o->begin_batch(o->ctx,true,wx,wy,c.viewport,1,true,def)||
        !o->set_offset(o->ctx,s->scene_x+c.shake_x,s->scene_y+c.shake_y)||
        !o->button_flash_disabled(o->ctx,!s->hud_present||!s->hud_should_update_time)||
        !mos_collect(s,o,q,cap,&count)) goto fail;
    for (size_t i=0;i<count;++i) {
        const MosQueueItem *item=&q[i];
        if (!o->forced_tint(o->ctx,item->sub.tint)) goto fail;
        if (item->type==MOS_FLAT) {
            if (!o->draw_flat(o->ctx,item->sub.live_object,item->rank)) goto fail;
        } else if (item->type==MOS_SHADOW_MARKER) {
            phase=MOS_SHADOW;
            if (!mos_shadow_mask(s,o,&c,q,count,item->rank)) goto fail;
            phase=MOS_WORLD;
        } else if (item->sub.kind==MOS_GROUND) {
            if (!mtc_render_layer(&s->ground,&s->collision,&c.actual_camera,&ground)) goto fail;
        } else if (item->sub.kind==MOS_PLAYER_OR_NPC) {
            McsAnimatorView v;
            if (!o->actor_before_primary(o->ctx,item->sub.live_object,item->rank)||
                !o->sample_body(o->ctx,item->sub.live_object,s->epoch,item->rank,&v)||
                v.role!=MCS_BODY||mcs_submit_catalog_sprite(&v,s->epoch,&o->sprites)==MCS_ERROR||
                !o->actor_after_primary(o->ctx,item->sub.live_object,item->rank)) goto fail;
        } else if (item->sub.kind==MOS_LIGHT_OWNER) {
            if (!mos_draw_light(s,o,item)) goto fail;
        } else if (!o->other_native_normal(o->ctx,item->sub.live_object,item->rank)) goto fail;
    }
    /* CollisionLayer's explicit post-queue draw is known no-op in this hidden
     * normal branch; no debug art or hidden-layer CPU override. */
    phase=MOS_HUD_TARGET;
    if (!o->end_batch(o->ctx,false)||!o->hook(o->ctx,MOS_WRAP_CAMERA_HUD)||
        !o->bind_target(o->ctx,c.hud,c.projection)||!o->clear_color(o->ctx,transparent)||
        !o->begin_batch(o->ctx,true,0,0,c.viewport,1,false,def)||!o->end_batch(o->ctx,false)||
        !o->begin_batch(o->ctx,false,wx,wy,c.viewport,1,true,def)||
        (!s->hide_overlay&&!o->hook(o->ctx,MOS_VISIT_OVERLAY))||!o->end_batch(o->ctx,false)||
        !o->begin_batch(o->ctx,false,wx,wy,c.viewport,1,false,def)||
        !o->button_flash_disabled(o->ctx,false)) goto fail;
    if (s->camera_must_frame_actor&&
        !mhd_draw_damage_bucket(s->damage,s->camera_actor_player_id,s->cheat8,o->font_draw,o->ctx))
        goto fail;
    for (size_t i=0;i<s->live_player_count;++i)
        if (!mhd_draw_damage_bucket(s->damage,s->live_players[i],s->cheat8,o->font_draw,o->ctx)) goto fail;
    if (!o->end_batch(o->ctx,false)) goto fail;
    bool show_hud=!s->hide_hud&&s->cheat8<2;
    if (show_hud&&(!o->begin_batch(o->ctx,false,0,0,c.viewport,1,false,def)||
        !o->hook(o->ctx,MOS_CAMERA_HUD)||(s->hud_present&&!o->hook(o->ctx,MOS_MAIN_HUD_FOR_CAMERA))||
        !o->end_batch(o->ctx,false))) goto fail;
    phase=MOS_WIPE_TARGET;
    if (!o->bind_target(o->ctx,c.wipe,c.projection)||
        !o->begin_batch(o->ctx,true,0,0,c.viewport,1,false,def)||
        !o->hook(o->ctx,MOS_CAMERA_WIPE)||!o->end_batch(o->ctx,true)) goto fail;
    phase=MOS_OUTPUT;
    MosShader hud=s->hud_out.program?s->hud_out:s->main_out;
    MosShader wipe=s->wipe_out.program?s->wipe_out:s->main_out;
    if (!hud.data||(s->alpha_mask_texture&&!wipe.data)||
        !o->clear_color(o->ctx,old.clear)||!o->set_shader_white(o->ctx,s->main_out)||
        !o->bind_target(o->ctx,old.target,old.projection)||
        !o->begin_batch(o->ctx,true,0,0,old.viewport,scale,false,s->main_out)||
        !o->set_offset(o->ctx,0,0)||!o->hook(o->ctx,MOS_CONTEXT)||!o->hook(o->ctx,MOS_UNDER_GAME)||
        !mos_quad(o,&c,MOS_OVER_WORLD,c.world)||!o->end_batch(o->ctx,false)||
        !o->set_shader_white(o->ctx,hud)||!o->begin_batch(o->ctx,false,0,0,old.viewport,scale,false,hud)||
        !mos_quad(o,&c,MOS_OVER_HUD,c.hud)) goto fail;
    if (s->alpha_mask_texture&&(!o->end_batch(o->ctx,false)||!o->set_shader_white(o->ctx,wipe)||
        !o->begin_batch(o->ctx,false,0,0,old.viewport,scale,false,wipe)||
        !mos_quad(o,&c,MOS_OVER_WIPE,c.wipe))) goto fail;
    if (!o->hook(o->ctx,MOS_CAMERA_GRID)||(show_hud&&s->hud_present&&!o->hook(o->ctx,MOS_GLOBAL_HUD)))
        goto fail;
    return MOS_COMMANDS_COMPLETE; /* final batch remains open by contract */
fail:
    o->abort_restore(o->ctx,&old,phase);
    return phase;
}
#endif
