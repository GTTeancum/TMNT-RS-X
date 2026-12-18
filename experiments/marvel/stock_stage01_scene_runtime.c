#include "stock_stage01_scene_runtime.h"

bool marvel_stock_stage01_scene_bind_actor_list(MarvelStockStage01SceneRuntime *s,
                                                MarvelStockActorListLayer *live)
{
    return s&&!s->failed&&marvel_stock_actor_list_layer_bind(live,&s->layer);
}

static bool read_clocks(void *ctx,MarvelSceneClocks *out)
{
    MarvelStockStage01SceneRuntime *s=ctx;
    return s->native.observe_scene_clocks(s->native.world,out);
}
static bool write_freeze(void *ctx,float v)
{
    MarvelStockStage01SceneRuntime *s=ctx;
    return s->native.set_scene_freeze(s->native.world,v);
}

static bool layer(MarvelStockStage01SceneRuntime *s,MarvelWorldPhase p,float dt)
{
    if (!s->native.native_tile_layers_before_go(s->native.world,p,dt)) return false;
    bool ok;
    if (p==MARVEL_SCENE_PLAYFIELD_TICK)
        ok=marvel_stock_game_object_layer_tick(&s->layer,&s->next_tick,dt);
    else if (p==MARVEL_SCENE_PLAYFIELD_POST_TICK)
        ok=marvel_stock_game_object_layer_post(&s->layer,dt);
    else
        ok=marvel_stock_game_object_layer_freeze(&s->layer,&s->next_tick,dt);
    return ok&&s->native.native_playfield_after_go(s->native.world,p,dt);
}
static bool terrain(MarvelStockStage01SceneRuntime *s,bool post)
{
    const MarvelCookedHeightBinding m={&s->content->collision,s->content->height_rows,s->content->height_count};
    for (size_t i=0;i<s->native.active_body_count(s->native.world);++i) {
        MarvelSoloBody *body=NULL;
        MarvelStockDisplacement *motion=NULL;
        if (!s->native.active_body(s->native.world,i,&body,&motion)||!body||!motion)
            return false;
        if (post) {
            if (!marvel_stock_rigid_post_terrain3d(body,&m)) return false;
        } else if (body->mask&MARVEL_BODY_PLAYFIELD) {
            MarvelStockTerrainSweepOps o={0};
            if (!s->native.active_body_terrain(s->native.world,i,&o)||
                !marvel_stock_stage01_sweep(body,motion,&m,&o))
                return false;
        }
    }
    return true;
}

static bool camera(MarvelStockStage01SceneRuntime *s)
{
    MarvelStockPhysicalCamera c={0};
    MarvelRingRect bounds;
    bool active;
    if (!s->native.read_physical_camera(s->native.world,&c)||
        !marvel_stock_camera_physical_bounds(c,&bounds,&active))
        return false;
    if (!active) return true; /* no per-body reset on a disabled camera phase */
    for (size_t i=0;i<s->native.active_body_count(s->native.world);++i) {
        MarvelSoloBody *body=NULL;
        MarvelStockDisplacement *motion=NULL;
        MarvelStockBodyFollow f={0};
        if (!s->native.active_body(s->native.world,i,&body,&motion)||!body||!motion)
            return false;
        if (body->mask&MARVEL_BODY_CAMERA) {
            const MarvelRingPoint prior=body->p;
            if (!s->native.read_body_camera_follow(s->native.world,i,&f)||
                !marvel_stock_camera_clamp_one(body,bounds,f))
                return false;
            marvel_stock_rigid_body_note_position(motion,prior,body->p);
            if (!s->native.after_camera_body_position(s->native.world,i,body)) return false;
        } else {
            body->camera_collision=(MarvelRingPoint){0};
        }
    }
    return true;
}

static bool links(MarvelStockStage01SceneRuntime *s,MarvelWorldPhase phase)
{
    for (size_t i=0;i<s->native.active_body_count(s->native.world);++i) {
        MarvelSoloBody *body=NULL;
        MarvelStockDisplacement *unused=NULL;
        if (!s->native.active_body(s->native.world,i,&body,&unused)||!body) return false;
        if (phase==MARVEL_BODY_TICK_LINKS) {
            if (!marvel_stock_body_link_tick(&s->rigid_links,body)) return false;
        } else if (phase==MARVEL_BODY_TICK_FALLTHROUGH) {
            marvel_body_finish_fallthrough(body);
        } else if (!(body->mask&MARVEL_BODY_PLAYFIELD)&&body->enabled) {
            bool parent;
            if (!s->native.read_link_parent(s->native.world,i,&parent)||
                !marvel_stock_body_link_sync(&s->rigid_links,body,parent))
                return false;
        }
    }
    return true;
}

bool marvel_stock_stage01_scene_invalidate_body(MarvelStockStage01SceneRuntime *s,MarvelBodyPairItem *a,
                                                bool disabled,bool owner_found)
{
    return s&&!s->failed&&marvel_stock_body_invalidate(&s->pending_bodies,a,disabled,owner_found,
                                                      &s->rigid_pairs,s->native.world);
}
size_t marvel_stock_stage01_scene_active_body_count(const MarvelStockStage01SceneRuntime *s)
{
    return s?s->body_cache.active.count:0;
}
bool marvel_stock_stage01_scene_active_body(const MarvelStockStage01SceneRuntime *s,size_t i,
                                            MarvelSoloBody **body,MarvelStockDisplacement **motion)
{
    if (!s||!body||!motion||!s->body_cache.active.item||
        i>=s->body_cache.active.count||i>=s->body_cache.active.capacity) return false;
    MarvelBodyPairItem *a=s->body_cache.active.item[i];
    if (!a||!a->body||!a->motion) return false;
    *body=a->body;*motion=a->motion;
    return true;
}
static bool capture_bodies(MarvelStockStage01SceneRuntime *s)
{
    if (!marvel_stock_body_drain(&s->pending_bodies,&s->body_cache,&s->rigid_pairs,s->native.world)||
        s->native.active_body_count(s->native.world)!=s->body_cache.active.count) return false;
    for (size_t i=0;i<s->body_cache.active.count;++i) {
        MarvelSoloBody *live=NULL;
        MarvelStockDisplacement *motion=NULL;
        const MarvelBodyPairItem *entry=s->body_cache.active.item[i];
        if (!entry||!s->native.active_body(s->native.world,i,&live,&motion)||
            live!=entry->body||motion!=entry->motion) return false;
    }
    return true;
}

static bool step(void *ctx,MarvelWorldPhase p,float dt)
{
    MarvelStockStage01SceneRuntime *s=ctx;
    switch (p) {
        case MARVEL_SCENE_PLAYFIELD_TICK:
        case MARVEL_SCENE_PLAYFIELD_POST_TICK:
        case MARVEL_SCENE_FREEZE_ONLY_LAYERS:
            return layer(s,p,dt);
        case MARVEL_BODY_CAPTURE_CACHE:
            return capture_bodies(s);
        case MARVEL_BODY_TEST_PAIRS:
            return marvel_stock_body_pairs(&s->body_cache,&s->rigid_pairs,s->native.world,&s->body_pair_stats);
        case MARVEL_BODY_TICK_ALL:
            for (size_t i=0;i<s->native.active_body_count(s->native.world);++i) {
                MarvelSoloBody *body=NULL;
                MarvelStockDisplacement *stock=NULL;
                if (!s->native.active_body(s->native.world,i,&body,&stock)||
                    !marvel_stock_rigid_body_tick(body,stock,dt))
                    return false;
            }
            return true;
        case MARVEL_BODY_TEST_CAMERA:
            return camera(s);
        case MARVEL_BODY_TEST_PLAYFIELD_FIRST:
        case MARVEL_BODY_TEST_PLAYFIELD_AGAIN:
            return terrain(s,false);
        case MARVEL_BODY_TICK_LINKS:
        case MARVEL_BODY_TICK_FALLTHROUGH:
        case MARVEL_BODY_SYNC_LINKED_OWNERS:
            return links(s,p);
        case MARVEL_BODY_POST_TICK_ALL:
            return terrain(s,true);
        case MARVEL_ATTACK_VISIT_LIVE_BOXES: {
            MarvelStockAttackOps attack;
            MarvelStockAttackDrainOps drain;
            s->contacts.next_physical_pending=&s->pending_bodies;
            return marvel_stock_scene_contact_ops(&s->contacts,&attack)&&
                   marvel_stock_scene_contact_drain(&s->contacts,&drain)&&
                   marvel_stock_attack_drain(&s->pending_attacks,&s->attack_caches,&drain)&&
                   marvel_stock_attack_pass(&s->attack_caches,&attack,&s->contacts);
        }
        case MARVEL_SCENE_DAMAGE_DISPLAY:
            return mhd_tick_display(s->damage_display,dt);
        default:
            return s->native.remaining_phase(s->native.world,p,dt);
    }
}

bool marvel_stock_stage01_scene_tick(MarvelStockStage01SceneRuntime *s,float dt)
{
    if (!s||s->failed||!s->content||!s->content->has_collision||!s->content->has_ground||
        !s->content->has_object_layer||!s->content->height_rows||
        !s->boot_result||s->boot_result->failed||!s->boot_result->focused||
        !s->native.observe_scene_clocks||!s->native.set_scene_freeze||!s->native.remaining_phase||
        !s->native.native_tile_layers_before_go||!s->native.native_playfield_after_go||
        !s->native.active_body_count||!s->native.active_body||!s->native.active_body_terrain||
        !s->native.read_physical_camera||!s->native.read_body_camera_follow||
        !s->native.after_camera_body_position||!s->native.read_link_parent||!s->contacts.actor_view||!s->damage_display)
        return false;

    const MarvelSoloSceneOps clocks={.phase=step,.read=read_clocks,.write_freeze=write_freeze,.local_seats=1};
    if (!marvel_solo_scene_tick(&clocks,s,dt)) {
        s->failed=true; /* a partial stock tick is not rolled back and replayed */
        return false;
    }
    return true;
}
