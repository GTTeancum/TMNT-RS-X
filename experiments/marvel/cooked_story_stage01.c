#include "cooked_story_stage01.h"
#include <string.h>

static const uint8_t engine_path[]="Global/EngineSettings",menu_path[]="Global/MenuSettings";
static const uint8_t global_path[]="Global/GameSettings",stages_path[]="Stages/StageData";
#define KEY(x) ((MarvelCookedBytes){x,sizeof(x)-1u})

static bool failed(MarvelNYStoryStartup *s,MarvelNYStoryFault why)
{
    if (s && s->phase!=MARVEL_NY_STORY_FAILED) {
        s->fault=why;
        s->phase=MARVEL_NY_STORY_FAILED;
    }
    return false;
}
static bool accepted(MarvelNYStoryStartup *s,bool ok)
{
    return ok||failed(s,MARVEL_NY_STORY_NATIVE_STEP);
}
static bool active_context(MarvelNYStoryStartup *s,MarvelNYStoryContext kind,MarvelStage01Id context)
{
    return context&&s->ticket&&s->ops->owns_entered_context(s->ops->ctx,kind,s->ticket,context);
}
static bool path_is(MarvelCookedBytes b,const char *p)
{
    if(!b.data||!p||b.size!=strlen(p)) return false;
    for(size_t i=0;i<b.size;++i) {
        uint8_t x=b.data[i],y=(uint8_t)p[i];
        if(x=='\\') x='/';
        if(y=='\\') y='/';
        if(x!=y) return false;
    }
    return true;
}
static bool load(MarvelNYStoryStartup *s,MarvelCookedBytes key,MarvelNYStoryBuffer b,
                 MarvelCookedBytes *out,MarvelNYStoryFault why)
{
    const MarvelStage01NativeBuffers *native=&s->buffers->native;
    s->file_status=marvel_cooked_open_typed(key,&s->ops->files,native->path,native->path_size,
                                           b.data,b.size,native->staging,native->staging_size,out);
    return s->file_status==MARVEL_COOKED_CONTENT_OK||failed(s,why);
}

static bool separate(MarvelNYStoryBuffer a,MarvelNYStoryBuffer b)
{
    /* Bounds are explicit and all retained bytes must survive subsequent reads. */
    uintptr_t x=(uintptr_t)a.data,y=(uintptr_t)b.data;
    return x<=y ? y-x>=a.size : x-y>=b.size;
}
static bool buffers_ok(const MarvelNYStoryBuffers *b)
{
    if(!b) return false;
    const MarvelStage01NativeBuffers *n=&b->native;
    const MarvelNYStoryBuffer a[]={b->engine,b->menu,b->game,b->stages,b->illustration,
        {n->scene,n->scene_capacity},{n->playfield,n->playfield_capacity},
        {n->staging,n->staging_size},{(uint8_t *)n->path,n->path_size}};
    if(!n->height_rows||!n->height_capacity||
       n->height_capacity>SIZE_MAX/sizeof *n->height_rows)
        return false;
    const MarvelNYStoryBuffer h={(uint8_t *)n->height_rows,n->height_capacity*sizeof *n->height_rows};
    for(size_t i=0;i<sizeof a/sizeof a[0];++i) {
        if(!a[i].data||!a[i].size||!separate(a[i],h)) return false;
        for(size_t j=0;j<i;++j) if(!separate(a[i],a[j])) return false;
    }
    return true;
}
static bool ops_ok(const MarvelNYStoryOps *o)
{
    return o&&o->files.open_relative&&o->files.pull&&o->files.close&&o->adopt_globals&&
          o->catalog_prepared&&o->observe_selection&&o->lookup_native_stage&&
          o->copy_local_custom_profile_to_active&&o->mark_unique_player_saves&&
          o->set_current_stage&&o->native_is_host&&o->stage_switch_host_notice&&o->stop_character_select_vo_bus&&
          o->set_illustration_entry&&o->request_context&&o->owns_entered_context&&
          o->illustration_init_prefix&&o->illustration_adopt_and_init&&o->illustration_reset&&
          o->observe_illustration_tail&&o->send_cinematic_done_20&&o->set_illustration_index&&
          o->latch_illustration_end&&o->illustration_switch_callback&&o->illustration_end_host_notice&&
          o->illustration_end_fade_out_music&&o->illustration_defs.cast&&o->illustration_defs.chapter_start&&
          o->illustration_defs.action&&o->illustration_defs.voice&&o->illustration_defs.chapter_end&&
          o->illustration_defs.finish&&o->scene_defs.read_native_row&&o->scene_defs.group_member&&
          o->scene_defs.group_complete&&o->field_defs.tile_layer&&o->field_defs.game_object_layer&&
          o->adopt_loaded_room&&o->world.step&&o->world.describe&&o->world.object_count&&o->world.object_at&&
          o->world.actor&&o->world.entrance&&o->world.bind_hooks;
}

bool marvel_ny_story_prepare(MarvelNYStoryStartup *s,const MarvelNYStoryOps *o,const MarvelNYStoryBuffers *b)
{
    MarvelCookedBytes bytes;
    bool prepared=false;
    if(!s||s->phase!=MARVEL_NY_STORY_EMPTY) return false;
    if(!ops_ok(o)||!buffers_ok(b)) return failed(s,MARVEL_NY_STORY_SOURCE_INPUT);
    s->ops=o;s->buffers=b;
    if(!load(s,KEY(engine_path),b->engine,&bytes,MARVEL_NY_STORY_ENGINE_FILE)) return false;
    if(!marvel_cooked_boot_engine_settings(bytes,&s->globals.engine))
        return failed(s,MARVEL_NY_STORY_ENGINE_DATA);
    if(!load(s,KEY(menu_path),b->menu,&bytes,MARVEL_NY_STORY_MENU_FILE)) return false;
    if(!marvel_cooked_boot_menu_settings(bytes,&s->globals.menu))
        return failed(s,MARVEL_NY_STORY_MENU_DATA);
    if(!load(s,KEY(global_path),b->game,&bytes,MARVEL_NY_STORY_GLOBAL_FILE)) return false;
    s->global_status=marvel_cooked_game_settings_read(bytes,&o->game_defs,&s->globals.game,&s->global_issue);
    if(s->global_status!=MARVEL_GAME_SETTINGS_OK) return failed(s,MARVEL_NY_STORY_GLOBAL_DATA);
    if(!load(s,KEY(stages_path),b->stages,&s->globals.stages,MARVEL_NY_STORY_STAGE_FILE)) return false;
    s->stage_status=marvel_cooked_stage_list_read(s->globals.stages,&o->stage_defs,&s->stage_issue);
    if(s->stage_status!=MARVEL_STAGE_LIST_OK) return failed(s,MARVEL_NY_STORY_STAGE_DATA);
    if(s->globals.engine.max_players<=0||!accepted(s,o->adopt_globals(o->ctx,&s->globals)))
        return failed(s,MARVEL_NY_STORY_SOURCE_INPUT);
    if(!o->catalog_prepared(o->ctx,&prepared))
        return failed(s,MARVEL_NY_STORY_CATALOG);
    if(!prepared&&!marvel_ny_prepare_character_catalog(&o->catalog,(unsigned)s->globals.engine.max_players))
        return failed(s,MARVEL_NY_STORY_CATALOG);
    s->phase=MARVEL_NY_STORY_READY;
    return true;
}

static bool transition(MarvelNYStoryStartup *s,MarvelNYStoryContext context,bool fade_music)
{
    const MarvelNYStorySwitch request={context,1.f,{0,0,0,255},false,fade_music};
    MarvelStage01Id ticket=0;
    if(!s->ops->request_context(s->ops->ctx,&request,&ticket)||!ticket)
        return failed(s,MARVEL_NY_STORY_CONTEXT);
    s->ticket=ticket;
    s->context=0;
    return true;
}

bool marvel_ny_story_confirmed(MarvelNYStoryStartup *s,MarvelStage01Id seat)
{
    if(!s||s->phase!=MARVEL_NY_STORY_READY||!seat) return false;
    const MarvelNYStoryOps *o=s->ops;
    MarvelNYStorySelection v={0};
    if(!o->observe_selection(o->ctx,seat,&v))
        return failed(s,MARVEL_NY_STORY_SELECTION);
    if(v.seat!=seat||!v.story||!v.local||v.connected||!v.confirmed||v.prologue||
       v.eligible_seats!=1||v.hero_limit!=2||v.current_hero>=v.hero_limit||
       v.story_difficulty<0||v.story_difficulty>2||
       marvel_ny_ready_hero_count(v.heroes,2)!=2)
        return false; /* honest out-of-scope/unready user selection, no side effects */
    for(size_t i=0;i<2;++i)
        if(!v.heroes[i].info||v.heroes[i].disabled||!v.heroes[i].actor_template||
           !v.heroes[i].actor_template[0]) return false;
    if(!v.stage_name.data||!v.stage_name.size) return false;
    s->stage_status=marvel_cooked_stage_list_find(s->globals.stages,v.stage_name,&s->stage,&s->stage_issue);
    if(s->stage_status==MARVEL_STAGE_LIST_NOT_FOUND) return false;
    if(s->stage_status!=MARVEL_STAGE_LIST_OK)
        return failed(s,MARVEL_NY_STORY_STAGE_DATA);
    if(!s->stage.game_stage||s->stage.room_count!=1||
       !marvel_cooked_stage_room_at(&s->stage,0,&s->room)||
       !path_is(s->room,marvel_stage01_scene_path)||!path_is(s->stage.intro,marvel_stage01_illustration_path))
        return false; /* validate scoped adapter; never substitute missing paths */
    s->seat=seat;
    s->story_difficulty=v.story_difficulty;
    if(!o->lookup_native_stage(o->ctx,&s->stage,&s->native_stage)||!s->native_stage)
        return failed(s,MARVEL_NY_STORY_SELECTION);
    if(!accepted(s,o->copy_local_custom_profile_to_active(o->ctx))||
       !accepted(s,o->mark_unique_player_saves(o->ctx,s->native_stage))||
       !accepted(s,o->set_current_stage(o->ctx,s->native_stage))||
       !accepted(s,o->set_illustration_entry(o->ctx,s->stage.intro))||
       !transition(s,MARVEL_NY_STORY_ILLUSTRATION,true))
        return false;
    bool host=false;
    if(!accepted(s,o->native_is_host(o->ctx,&host))||
       (host&&!accepted(s,o->stage_switch_host_notice(o->ctx,s->native_stage,true,false))))
        return false;
    if(!accepted(s,o->stop_character_select_vo_bus(o->ctx))) return false;
    s->phase=MARVEL_NY_STORY_WAIT_ILLUSTRATION;
    return true;
}

bool marvel_ny_story_illustration_init(MarvelNYStoryStartup *s,MarvelStage01Id context)
{
    if(!s||s->phase!=MARVEL_NY_STORY_WAIT_ILLUSTRATION||
        !active_context(s,MARVEL_NY_STORY_ILLUSTRATION,context)) return false;
    const MarvelNYStoryOps *o=s->ops;
    s->context=context;
    if(!accepted(s,o->illustration_init_prefix(o->ctx,context))||
       !load(s,s->stage.intro,s->buffers->illustration,&s->illustration_payload,MARVEL_NY_STORY_ILLUSTRATION_FILE))
        return false;
    s->illustration_status=marvel_cooked_cutscene_read(s->illustration_payload,&o->illustration_defs,
                                                      &s->illustration_issue);
    if(s->illustration_status!=MARVEL_COOKED_ACTION_OK)
        return failed(s,MARVEL_NY_STORY_ILLUSTRATION_DATA);
    if(!accepted(s,o->illustration_adopt_and_init(o->ctx,context,s->stage.intro,false,false,true)))
        return false;
    s->phase=MARVEL_NY_STORY_ILLUSTRATION_INITIALIZED;
    return true;
}

bool marvel_ny_story_illustration_reset(MarvelNYStoryStartup *s,MarvelStage01Id context)
{
    if(!s||s->phase!=MARVEL_NY_STORY_ILLUSTRATION_INITIALIZED||s->context!=context||
        !active_context(s,MARVEL_NY_STORY_ILLUSTRATION,context)) return false;
    if(!accepted(s,s->ops->illustration_reset(s->ops->ctx,context))) return false;
    s->phase=MARVEL_NY_STORY_PLAY_ILLUSTRATION;
    return true;
}

bool marvel_ny_story_illustration_tail(MarvelNYStoryStartup *s,MarvelStage01Id context)
{
    if(!s||s->phase!=MARVEL_NY_STORY_PLAY_ILLUSTRATION||s->context!=context||
       !active_context(s,MARVEL_NY_STORY_ILLUSTRATION,context)) return false;
    const MarvelNYStoryOps *o=s->ops;
    MarvelNYStoryIllustrationView v={0};
    if(!accepted(s,o->observe_illustration_tail(o->ctx,context,&v))) return false;
    const bool natural=v.done||!v.active;
    if(!natural&&!v.hold_to_skip_triggered) return true;
    if(natural) {
        if(!accepted(s,o->send_cinematic_done_20(o->ctx,s->stage.intro))||
           !accepted(s,o->set_illustration_index(o->ctx,context,1))||
           !accepted(s,o->latch_illustration_end(o->ctx,context))) return false;
    } else {
        if(!accepted(s,o->latch_illustration_end(o->ctx,context))||
           !accepted(s,o->send_cinematic_done_20(o->ctx,s->stage.intro))) return false;
    }
    if(!accepted(s,o->illustration_switch_callback(o->ctx,context))) return false;
    /* End calls the optional callback before testing IsHost. Provider returns
     * current native state; do not use the earlier menu value. */
    bool host=false,fade_music=false;
    if(!accepted(s,o->native_is_host(o->ctx,&host))||
       (host&&!accepted(s,o->illustration_end_host_notice(o->ctx,context)))||
       !accepted(s,o->illustration_end_fade_out_music(o->ctx,&fade_music))||
       !transition(s,MARVEL_NY_STORY_STAGE,fade_music))
        return false;
    s->phase=MARVEL_NY_STORY_WAIT_STAGE;
    return true;
}

static bool native_step(void *world,MarvelStage01Step step,const char *path)
{
    MarvelNYStoryStartup *s=world;
    const MarvelNYStoryOps *o=s->ops;
    if(step!=MARVEL_NY_LOAD_SCENE)
        return o->world.step(o->world.world,step,path);
    if(!path_is(s->room,path)) return failed(s,MARVEL_NY_STORY_NATIVE_ROOM);
    const MarvelStage01ContentStatus rc=marvel_stage01_load_native_content(&o->files,&o->scene_defs,
        &o->field_defs,&s->buffers->native,&s->world_content,&s->content_failure);
    if(rc!=MARVEL_NY_CONTENT_OK) return failed(s,MARVEL_NY_STORY_NATIVE_ROOM);
    return o->adopt_loaded_room(o->ctx,s->native_stage,s->room,&s->world_content);
}
static bool native_describe(void *w,MarvelStage01WorldData *d)
{const MarvelStage01Ops *o=&((MarvelNYStoryStartup *)w)->ops->world;return o->describe(o->world,d);}
static size_t native_count(void *w)
{const MarvelStage01Ops *o=&((MarvelNYStoryStartup *)w)->ops->world;return o->object_count(o->world);}
static bool native_object(void *w,size_t i,MarvelStage01Object *p)
{const MarvelStage01Ops *o=&((MarvelNYStoryStartup *)w)->ops->world;return o->object_at(o->world,i,p);}
static bool native_actor(void *w,MarvelStage01ActorOp k,MarvelStage01Id i)
{const MarvelStage01Ops *o=&((MarvelNYStoryStartup *)w)->ops->world;return o->actor(o->world,k,i);}
static bool native_entrance(void *w,MarvelStage01Id i,const char *n,bool def)
{const MarvelStage01Ops *o=&((MarvelNYStoryStartup *)w)->ops->world;return o->entrance(o->world,i,n,def);}
static bool native_bind(void *w,MarvelStage01Id a,MarvelStage01Id b,MarvelStage01Id c,
                        MarvelStage01Id d,MarvelStage01Id e,MarvelStage01Id f)
{const MarvelStage01Ops *o=&((MarvelNYStoryStartup *)w)->ops->world;return o->bind_hooks(o->world,a,b,c,d,e,f);}
static MarvelStage01Ops adapter(MarvelNYStoryStartup *s)
{
    return (MarvelStage01Ops){s,native_step,native_describe,native_count,native_object,native_actor,
                            native_entrance,native_bind};
}

bool marvel_ny_story_stage_init(MarvelNYStoryStartup *s,MarvelStage01Id context)
{
    if(!s||s->phase!=MARVEL_NY_STORY_WAIT_STAGE||!active_context(s,MARVEL_NY_STORY_STAGE,context))
        return false;
    s->context=context;
    const MarvelStage01Ops a=adapter(s);
    if(!marvel_stage01_boot(&s->boot,&a)) return failed(s,MARVEL_NY_STORY_NATIVE_STEP);
    s->phase=MARVEL_NY_STORY_STAGE_INITIALIZED;
    return true;
}
bool marvel_ny_story_stage_reset(MarvelNYStoryStartup *s,MarvelStage01Id context)
{
    if(!s||s->phase!=MARVEL_NY_STORY_STAGE_INITIALIZED||s->context!=context||
       !active_context(s,MARVEL_NY_STORY_STAGE,context))
        return false;
    const MarvelStage01Ops a=adapter(s);
    if(!marvel_stage01_first_focus(&s->boot,&a)) return failed(s,MARVEL_NY_STORY_NATIVE_STEP);
    s->phase=MARVEL_NY_STORY_FOCUSED;
    return true;
}
