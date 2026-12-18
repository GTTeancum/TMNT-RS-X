#ifndef MARVEL_COOKED_GROUND_DRAW_BIND_H
#define MARVEL_COOKED_GROUND_DRAW_BIND_H
#include "cooked_playfield_read.h"
#include "opening_tile_commands.h"

typedef struct MarvelCookedGroundDraw {
    const MarvelCookedTileLayer *data;
    MtcTexture base_atlas;
    bool real_tileset_has_no_animation;
    void *renderer;
    bool (*submit)(void *,const MtcTileCommand *);
} MarvelCookedGroundDraw;

static inline bool marvel_cooked_ground_cell(void *state,unsigned x,unsigned y,MtcCell *out)
{
    const MarvelCookedGroundDraw *b=state;
    int32_t id;
    uint8_t effect;
    if (!b||!out||x>INT_MAX||y>INT_MAX||
        !marvel_cooked_tile_word(b->data,(int)x,(int)y,&id,&effect)) return false;
    *out=(MtcCell){.id=id,.texture_id=0,.effect=effect};
    return true;
}
static inline bool marvel_cooked_ground_texture(void *state,unsigned id,MtcTexture *out)
{
    const MarvelCookedGroundDraw *b=state;
    if (!b||!out||id!=0||!b->base_atlas.native_texture) return false;
    *out=b->base_atlas;
    return true;
}
static inline bool marvel_cooked_ground_anim(void *state,int32_t tile_id,bool *bound,MtcBoundAnim *unused)
{
    const MarvelCookedGroundDraw *b=state;
    (void)unused;
    if (!b||!bound||tile_id<=0||!b->real_tileset_has_no_animation) return false;
    *bound=false;
    return true;
}
static inline bool marvel_cooked_ground_submit(void *state,const MtcTileCommand *command)
{
    const MarvelCookedGroundDraw *b=state;
    return b&&b->submit&&b->submit(b->renderer,command);
}

/* Pass only authenticated Ground data and the real resolved Tileset/atlas
 * handle. The priority comes from the active renderer's resolved table. */
static inline bool marvel_cooked_ground_draw_ops(MarvelCookedGroundDraw *b,MtcTileOps *out)
{
    if (!b||!b->data||!out||!b->submit||
        !marvel_cooked_string_equals(b->data->description,"Ground")||
        !marvel_cooked_string_equals(b->data->tileset_info,"tk_template")||
        !marvel_cooked_string_equals(b->data->tileset_asset,"Level\\Tileset\\tk_template")||
        !b->real_tileset_has_no_animation||b->base_atlas.width!=176||b->base_atlas.height!=104)
        return false;
    *out=(MtcTileOps){.ctx=b,.read_cell=marvel_cooked_ground_cell,
        .resolve_texture=marvel_cooked_ground_texture,.bind_anim=marvel_cooked_ground_anim,
        .submit_tile_in_active_renderer=marvel_cooked_ground_submit};
    return true;
}
#endif
