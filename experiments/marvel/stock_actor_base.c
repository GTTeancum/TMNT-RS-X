#include "stock_actor_base.h"
#include <math.h>

static const MarvelCookedRoleField *read_field(const MarvelStage01TypedCatalog *c,
    const MarvelStage01TypedActor *a,const char *type,const char *name,MarvelCookedRoleValueKind want,size_t width)
{
    const MarvelCookedRoleField *p=marvel_stage01_typed_scalar(c,a,type,name);
    return p&&p->kind==want&&p->width==width?p:NULL;
}

bool marvel_stock_actor_seed(MarvelStockActorBase *s,const MarvelStage01TypedCatalog *c,
                             const MarvelStage01TypedActor *a,MarvelStage01Id handle)
{
    if (!s||!c||!a||!handle||!isfinite(a->common.x)||!isfinite(a->common.y)||!isfinite(a->common.z))
        return false;
    MarvelStockActorBase t={.authored=a,.id=handle,.start_active=a->common.starts_active,
        .active=true,.disposed=true,.face_right_on_start=true};
    t.initial_position=t.position=(MarvelRingPoint){a->common.x,a->common.y,a->common.z};
    const MarvelCookedRoleField *box=read_field(c,a,"Actor2d","CollisionBox",MARVEL_ROLE_I32,4);
    if (box) {
        const MarvelCookedRoleField *ox=read_field(c,a,"Actor2d","CollisionCameraBoundsOffsetHorizontal",MARVEL_ROLE_I32,1);
        const MarvelCookedRoleField *oy=read_field(c,a,"Actor2d","CollisionCameraBoundsOffsetVertical",MARVEL_ROLE_I32,1);
        const MarvelCookedRoleField *set=read_field(c,a,"AnimatedGameObject","AnimationSet",MARVEL_ROLE_STRING,1);
        const MarvelCookedRoleField *face=read_field(c,a,"AnimatedGameObject","FaceRightOnStart",MARVEL_ROLE_BOOL,1);
        const MarvelCookedRoleField *m=read_field(c,a,"AnimatedGameObject","EnableAnimationMessagesOnStart",MARVEL_ROLE_BOOL,1);
        const MarvelCookedRoleField *re=read_field(c,a,"AnimatedGameObject","ReenableAnimationMessagesOnPlayAnimation",MARVEL_ROLE_BOOL,1);
        if (!ox||!oy||!set||!face||!m||!re) return false;
        t.has_actor_seed=true;
        t.collision_box=(MarvelRingRect){box->value.intv[0],box->value.intv[1],box->value.intv[2],box->value.intv[3]};
        t.camera_x_offset=ox->value.intv[0];t.camera_y_offset=oy->value.intv[0];
        t.animation_set_path=set->value.text[0];
        t.face_right_on_start=face->value.flag;
        t.animation_on_start=m->value.flag;
        t.reenable_messages_on_play=re->value.flag;
    }
    *s=t;
    return true;
}

bool marvel_stock_actor_scene_set(MarvelStockActorBase *a,MarvelStockSceneRegistry *next)
{
    if (!a||!a->authored) return false;
    if (a->scene_registry&&!marvel_stock_scene_unregister(a->scene_registry,a->authored->common.id,a->id))
        return false;
    a->scene_registry=next;
    if (a->has_body) a->body.has_scene=next!=NULL;
    return !next||marvel_stock_scene_register(next,a->authored->common.id,a->id);
}

static void sync_animation_coordinates(MarvelStockActorBase *a,MarvelRingPoint position)
{
    const MarvelRingPoint offset=a->animation_offset;
    const float y=position.y+offset.y,z=position.z+offset.z;
    a->animator_position_x=position.x+offset.x;
    a->animator_position_y=y-z;
}

bool marvel_stock_actor_base_set_position(MarvelStockActorBase *a,MarvelRingPoint p)
{
    if (!a||!isfinite(p.x)||!isfinite(p.y)||!isfinite(p.z)) return false;
    if (p.x!=a->position.x||p.y!=a->position.y||p.z!=a->position.z) {
        a->position=p;
        a->dirty=true;
    }
    if (!a->initialized) a->initial_position=p;
    if (a->has_actor_seed) sync_animation_coordinates(a,p);
    return !a->has_body||marvel_stock_rigid_body_set_position(&a->body,&a->displacement,a->position);
}

static bool reset_rigid(MarvelStockActorBase *a,MarvelStockActorBaseEffect emit,void *x)
{
    a->body.previous=a->body.intermediate=a->body.p;
    a->body.fall_through=a->body.fell_through=false;
    a->body.terrain_collision=(MarvelRingPoint){0};a->body.terrain_flags=0;
    a->displacement.invalid_quadrant=true;a->displacement.gravity_modified=false;
    if (!emit(x,a,MAS_RESET_LINKED_BODY)) return false;
    marvel_stock_reset_speed(&a->body,&a->displacement);
    a->body.wall_bound_x=a->body.wall_bound_y=true;
    a->body.camera_top=a->body.camera_bottom=true;
    a->body.displaced_by_tick=true;a->body.ignore_walls=false;
    a->displacement.pushed_against=0;
    a->displacement.playfield_passive_enabled=true;
    a->displacement.inside_pit=false;
    return true;
}
bool marvel_stock_actor2d_init(MarvelStockActorBase *a,MarvelStockActorBaseEffect emit,void *x)
{
    if (!a||!emit||!a->has_actor_seed) return false;
    const MarvelRingRect r=a->collision_box;
    if (!a->has_body&&(r.x||r.y||r.w||r.h)) {
        a->body=(MarvelSoloBody){.p=a->position,.box=r,.enabled=true,.has_scene=a->scene_registry!=NULL,
            .mask=65535u,.collide_with_tiles=65535u,.camera_offset_x=a->camera_x_offset,
            .camera_offset_y=a->camera_y_offset};
        a->has_body=true;
        if (!emit(x,a,MAS_CREATE_BODY)||!reset_rigid(a,emit,x)) return false;
    }
    marvel_stock_fsm_init(&a->fsm);
    if (!a->initialized&&!emit(x,a,MAS_REGISTER_FSM_STATES)) return false;
    if (!emit(x,a,MAS_INIT_OBJECT_DEFAULTS)) return false;
    a->initialized=true;
    a->disposed=false;
    return emit(x,a,MAS_INIT_ANIMATOR_AND_MESSAGES);
}
bool marvel_stock_actor2d_reset(MarvelStockActorBase *a,bool visibility_group,
                                 MarvelStockActorBaseEffect emit,void *x)
{
    if (!a||!emit||!a->has_actor_seed||!emit(x,a,MAS_RESET_PERSISTABLE)) return false;
    a->activate_by_screen=false;
    a->active=!visibility_group&&a->start_active;
    if (!emit(x,a,MAS_SET_ACTIVE)) return false;
    a->activate_by_screen=visibility_group;
    a->flip=false;
    if (!emit(x,a,MAS_SET_HORIZONTAL_FLIP)||!emit(x,a,MAS_CLEAR_NETWORK_LINK_AND_DYNAMIC_PRIORITY)||
        !emit(x,a,MAS_CLEAR_HIT_HISTORY_HANDOFF))
        return false;
    if (!marvel_stock_actor_base_set_position(a,a->initial_position)||
        !emit(x,a,MAS_SET_ACTUAL_POSITION)||
        (a->scene_registry&&!emit(x,a,MAS_INVALIDATE_ACTUAL_COLLISION))||
        !emit(x,a,MAS_RESET_ANIMATOR))
        return false;
    a->animation_enabled=a->animation_on_start;
    if (!emit(x,a,MAS_RESET_VISIBILITY)) return false;
    a->flip=!a->face_right_on_start;
    sync_animation_coordinates(a,a->position);
    if (!emit(x,a,MAS_SET_HORIZONTAL_FLIP)||!emit(x,a,MAS_SYNC_INITIAL_ANIMATOR_POSITION_COLOR))
        return false;
    a->body.time_off_ground=0.0f;
    if (!emit(x,a,MAS_SET_HORIZONTAL_FLIP)) return false;
    if (a->has_body) {
        if (!reset_rigid(a,emit,x)||!emit(x,a,MAS_INVALIDATE_BODY_AND_OBJECT)) return false;
        a->body.enabled=a->start_active; /* not current screen activation */
        if (!a->body.enabled) {
            a->body.terrain_collision=(MarvelRingPoint){0};
            if (!emit(x,a,MAS_RESET_LINKED_BODY)) return false;
        }
        a->body.fall_through=false;
        if (!marvel_stock_rigid_body_set_position(&a->body,&a->displacement,a->position)) return false;
        a->body.displacement_enabled=true;
    }
    return true;
}
