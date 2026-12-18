#include "cooked_stage01_content.h"

typedef struct Layers {
    const MarvelCookedPlayfieldOps *native;
    MarvelStage01NativeContent *out;
} Layers;

static bool on_tile(void *x,size_t i,const MarvelCookedTileLayer *tile)
{
    Layers *b=x;
    if (i==0&&!b->out->has_collision&&marvel_cooked_string_equals(tile->description,"Collision")) {
        b->out->collision=*tile;
        b->out->has_collision=true;
    } else if (i==1&&!b->out->has_ground&&marvel_cooked_string_equals(tile->description,"Ground")) {
        b->out->visible_ground=*tile;
        b->out->has_ground=true;
    } else return false;
    return b->native->tile_layer(b->native->ctx,i,tile);
}
static bool on_objects(void *x,size_t i,MarvelCookedBytes description,bool hidden)
{
    Layers *b=x;
    if (i!=2||b->out->has_object_layer) return false;
    b->out->has_object_layer=true;
    return b->native->game_object_layer(b->native->ctx,i,description,hidden);
}
static MarvelStage01ContentStatus failure(MarvelStage01ContentFailure *r,MarvelStage01ContentStatus stage,
                                          MarvelCookedContentStatus underlying)
{
    if (r) *r=(MarvelStage01ContentFailure){stage,underlying};
    return stage;
}
MarvelStage01ContentStatus marvel_stage01_load_native_content(const MarvelCookedFileOps *files,
    const MarvelCookedSceneOps *scene_ops,const MarvelCookedPlayfieldOps *layer_ops,
    const MarvelStage01NativeBuffers *b,MarvelStage01NativeContent *out,MarvelStage01ContentFailure *why)
{
    if (!files||!scene_ops||!layer_ops||!layer_ops->tile_layer||!layer_ops->game_object_layer||!b||!out||
        !b->height_rows||b->scene==b->playfield)
        return failure(why,MARVEL_NY_CONTENT_INPUT,MARVEL_COOKED_CONTENT_STREAM);
    static const uint8_t scene_path[]="Level/Scene2d/Level01/Level01";
    const MarvelCookedBytes logical={scene_path,sizeof scene_path-1u};
    MarvelStage01NativeContent s={0};
    MarvelCookedContentStatus r=marvel_cooked_open_typed(logical,files,b->path,b->path_size,
        b->scene,b->scene_capacity,b->staging,b->staging_size,&s.scene_bytes);
    if (r!=MARVEL_COOKED_CONTENT_OK) return failure(why,MARVEL_NY_CONTENT_SCENE_STREAM,r);
    if (!marvel_cooked_scene_read(s.scene_bytes,scene_ops,&s.scene))
        return failure(why,MARVEL_NY_CONTENT_SCENE_READER,MARVEL_COOKED_CONTENT_OK);

    /* Do not follow s.scene.base_scene: this is serialized editor metadata
     * and cooked Stage01 is already flattened. Follow only Playfield. */
    r=marvel_cooked_open_typed(s.scene.playfield,files,b->path,b->path_size,
        b->playfield,b->playfield_capacity,b->staging,b->staging_size,&s.playfield_bytes);
    if (r!=MARVEL_COOKED_CONTENT_OK) return failure(why,MARVEL_NY_CONTENT_PLAYFIELD_STREAM,r);

    Layers holder={layer_ops,&s};
    const MarvelCookedPlayfieldOps ops={.ctx=&holder,.tile_layer=on_tile,.game_object_layer=on_objects};
    if (!marvel_cooked_playfield_read(s.playfield_bytes,&ops,&s.playfield)||!s.playfield.is_3d||
        s.playfield.declared_layers!=3||s.playfield.accepted_layers!=3||
        !s.has_collision||!s.has_ground||!s.has_object_layer||s.collision.width<=0||s.collision.height<=0)
        return failure(why,MARVEL_NY_CONTENT_PLAYFIELD_READER,MARVEL_COOKED_CONTENT_OK);
    s.height_count=(size_t)s.collision.width*(size_t)s.collision.height;
    if (s.height_count>b->height_capacity)
        return failure(why,MARVEL_NY_CONTENT_HEIGHT_BUDGET,MARVEL_COOKED_CONTENT_OK);
    s.height_rows=b->height_rows;
    if (!marvel_cooked_heightmap(&s.collision,marvel_stage01_collision_mask,NULL,s.height_rows,s.height_count))
        return failure(why,MARVEL_NY_CONTENT_HEIGHT_MASK,MARVEL_COOKED_CONTENT_OK);
    *out=s;
    return failure(why,MARVEL_NY_CONTENT_OK,MARVEL_COOKED_CONTENT_OK);
}
