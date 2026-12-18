#include "marvel_rusher_rider_spawn.h"
#include <stddef.h>

MarvelRiderSpawnResult marvel_rusher_rider_spawn_from_owner_anchor(
    const MarvelRiderSpawnOps *o,MarvelRiderActor *parent)
{
    if(!o||!parent||!o->local_rusher||!o->local_rusher(o->ctx,parent)||
       !o->path||!o->keys||!o->key_at||!o->set_cursor||!o->position||
       !o->spawn_offset||!o->flipped||!o->spawn_enemy||!o->setup_rider||
       !o->authority||!o->live_id||!o->horizontal_value||
       !o->dispatch_rider_spawned||!o->add_to_current_wave||
       !o->clear_parent_delay||!o->clear_parent_camera_collision)
        return MARVEL_RIDER_UNSUPPORTED;

    /* The source evaluates the two anchor inputs and flip before entering
     * SpawnRider, including when the path is empty or keys exhausted. */
    const MarvelRiderPoint p=o->position(o->ctx,parent);
    const MarvelRiderPoint d=o->spawn_offset(o->ctx,parent);
    const MarvelRiderPoint anchor={p.x+d.x,p.y+d.y,p.z+d.z};
    const bool flipped=o->flipped(o->ctx,parent);
    const char *path=o->path(o->ctx,parent);
    if(!path||!*path) return MARVEL_RIDER_NO_REQUEST;

    int32_t count,cursor;
    if(!o->keys(o->ctx,parent,&count,&cursor)||count<0||cursor<0)
        return MARVEL_RIDER_UNSUPPORTED;
    if(cursor>=count) return MARVEL_RIDER_NO_REQUEST;

    MarvelRiderGuid key;
    MarvelRiderActor *child=NULL;
    if(!o->key_at(o->ctx,parent,cursor,&key)||
       !o->spawn_enemy(o->ctx,path,anchor,key,&child))
        return MARVEL_RIDER_UNSUPPORTED;
    if(child){
        o->set_cursor(o->ctx,parent,cursor+1);
        o->setup_rider(o->ctx,parent,child,flipped);
        if(o->authority(o->ctx,parent)){
            const MarvelRiderGuid child_id=o->live_id(o->ctx,child);
            const MarvelRiderPoint position=o->position(o->ctx,child);
            const MarvelRiderPoint direction={(float)o->horizontal_value(o->ctx,parent),0,0};
            o->dispatch_rider_spawned(o->ctx,parent,child_id,position,direction);
        }
        o->add_to_current_wave(o->ctx,child);
    }
    o->clear_parent_delay(o->ctx,parent);
    o->clear_parent_camera_collision(o->ctx,parent);
    return child?MARVEL_RIDER_SPAWNED:MARVEL_RIDER_ATTEMPT_NO_ACTOR;
}
