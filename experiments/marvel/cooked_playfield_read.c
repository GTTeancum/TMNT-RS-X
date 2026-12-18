#include "cooked_playfield_read.h"
#include <limits.h>
#include <math.h>

enum { WALL=128, FLOOR=256, PIT=512, SLOPE=12288, VOID_HEIGHT=32767, PIT_DEPTH=-768 };

static int16_t sign16(uint16_t v)
{
    return v<=INT16_MAX?(int16_t)v:(int16_t)(INT16_MIN+(int32_t)(v-UINT16_C(0x8000)));
}
static bool short_read(MarvelCookedReader *r,int16_t *out)
{
    MarvelCookedBytes b;
    if (!marvel_cooked_read_bytes(r,2,&b)) return false;
    *out=sign16((uint16_t)(b.data[0]|((uint16_t)b.data[1]<<8)));
    return true;
}
static size_t tile_bytes(unsigned encoding)
{
    return encoding==0?2u:encoding==1?3u:encoding==2?5u:0;
}
static bool tile_layer(MarvelCookedReader *r,MarvelCookedTileLayer *out)
{
    MarvelCookedTileLayer a={0};
    MarvelCookedBytes code;
    if (!marvel_cooked_string(r,&a.description)||!marvel_cooked_flag(r,&a.hidden)||
        !short_read(r,&a.version)||!short_read(r,&a.tileset_width)||
        !short_read(r,&a.tile_size)||!short_read(r,&a.tile_scale)||
        !marvel_cooked_string(r,&a.tileset_info)||!marvel_cooked_string(r,&a.tileset_asset))
        return false;
    if (a.version>=1&&!marvel_cooked_flag(r,&a.auto_collisions)) return false;
    if (a.version>=2) {
        a.has_parallax=true;
        if (!marvel_cooked_f32(r,&a.super_parallax_x)||!marvel_cooked_f32(r,&a.super_parallax_y))
            return false;
    }
    if (a.version>=3) {
        a.has_priority=true;
        if (!marvel_cooked_string(r,&a.priority)) return false;
    }
    if (!short_read(r,&a.width)||!short_read(r,&a.height)||a.width<0||a.height<0||
        !marvel_cooked_read_bytes(r,1,&code))
        return false;
    a.encoding=code.data[0];
    const size_t stride=tile_bytes(a.encoding),n=(size_t)a.width*(size_t)a.height;
    if (!stride||n>SIZE_MAX/stride||!marvel_cooked_read_bytes(r,n*stride,&a.words)) return false;
    *out=a;
    return true;
}

bool marvel_cooked_playfield_read(MarvelCookedBytes bytes,const MarvelCookedPlayfieldOps *o,MarvelCookedPlayfield *out)
{
    MarvelCookedReader r={.bytes=bytes};
    MarvelCookedPlayfield f={0};
    MarvelCookedBytes tag;
    int16_t n;
    if (!out||!o||!o->tile_layer||!o->game_object_layer||
        !marvel_cooked_string(&r,&tag)||
        !marvel_cooked_string_equals(tag,"Paris.Engine.Graphics.Playfield.PlayfieldReadWriter")||
        !marvel_cooked_i32(&r,&f.version)||f.version!=3||
        !marvel_cooked_flag(&r,&f.has_minimap)||!marvel_cooked_flag(&r,&f.is_3d)||
        !short_read(&r,&n)||n<0)
        return false;
    f.declared_layers=(size_t)n;
    for (size_t i=0;i<f.declared_layers;++i) {
        if (!marvel_cooked_string(&r,&tag)) return false;
        if (marvel_cooked_string_equals(tag,"Paris.Engine.Graphics.Playfield.TileLayer+TileLayerReadWriter")) {
            MarvelCookedTileLayer l;
            if (!tile_layer(&r,&l)) return false;
            /* Stock consumes but excludes an unexpected first Tileset path.
             * Hidden layers remain real layers; their geometry need not draw. */
            if (!i&&!marvel_cooked_string_equals(l.tileset_asset,"Editor\\collisionkit"))
                continue;
            if (!o->tile_layer(o->ctx,i,&l)) return false;
        } else if (marvel_cooked_string_equals(tag,"Paris.Engine.Graphics.Playfield.GameObjectLayer+GameObjectLayerReadWriter")) {
            MarvelCookedBytes description;
            bool hidden;
            if (!marvel_cooked_string(&r,&description)||!marvel_cooked_flag(&r,&hidden)||
                !o->game_object_layer(o->ctx,i,description,hidden))
                return false;
        } else if (!o->read_other_typed_layer||!o->read_other_typed_layer(o->ctx,i,tag,&r))
            return false;
        ++f.accepted_layers;
    }
    /* Only Playfield version 1 contains an embedded 3D heightmap. */
    if (r.at!=bytes.size) return false;
    *out=f;
    return true;
}

bool marvel_cooked_tile_word(const MarvelCookedTileLayer *l,int x,int y,int32_t *index,uint8_t *effect)
{
    if (!l||!index||!effect||x<0||x>=l->width||y<0||y>=l->height) return false;
    const size_t stride=tile_bytes(l->encoding);
    const size_t cell=(size_t)y*(size_t)l->width+(size_t)x;
    if (!stride||cell>SIZE_MAX/stride) return false;
    const size_t offset=cell*stride;
    if (!l->words.data||offset>l->words.size||stride>l->words.size-offset) return false;
    MarvelCookedReader r={.bytes={l->words.data+offset,stride}};
    if (l->encoding==0) *index=r.bytes.data[r.at++];
    else if (l->encoding==1) {
        int16_t v;
        if (!short_read(&r,&v)) return false;
        *index=v;
    } else if (!marvel_cooked_i32(&r,index))
        return false;
    *effect=r.bytes.data[r.at];
    return true;
}

bool marvel_stage01_collision_mask(void *unused,int32_t id,uint8_t effect,MarvelCookedTileMask *out)
{
    (void)unused;
    if (!out) return false;
    uint32_t mask;
    switch (id) {
        case 0: mask=0;break;
        case 4: mask=FLOOR;break;
        case 5: mask=WALL;break;
        case 14: case 22: mask=4096u;break;
        case 15: case 23: mask=8192u;break;
        default:return false;
    }
    uint32_t flipped=mask;
    if (effect&1u) {
        if (mask&4096u) flipped=(mask&~4096u)|8192u;
        else if (mask&8192u) flipped=(mask&~8192u)|4096u;
    }
    *out=(MarvelCookedTileMask){.mask=mask,.mask_with_flip=flipped};
    return true;
}

static bool mask_at(const MarvelCookedTileLayer *l,MarvelCookedMaskOfTile get,void *ctx,
                    int x,int y,MarvelCookedTileMask *out)
{
    int32_t i; uint8_t e;
    return marvel_cooked_tile_word(l,x,y,&i,&e)&&get(ctx,i,e,out);
}

/* FindHeight reports how many source rows were traversed and the height
 * increment for this run. Do not equate an empty/slope or non-row cell
 * to solid ground: mask values come from the original resolved Tile. */
static bool find_height(const MarvelCookedTileLayer *l,MarvelCookedMaskOfTile get,void *ctx,
                        int x,int y,int16_t *rise,int *length,uint32_t *slope)
{
    MarvelCookedTileMask m;
    if (y<=0||!mask_at(l,get,ctx,x,y,&m)) return false;
    *rise=0;*length=0;*slope=0;
    if (m.mask&WALL) {
        while (y>0&&(m.mask&WALL)) {
            --y;++*length;
            if (!mask_at(l,get,ctx,x,y,&m)) return false;
            *rise=sign16((uint16_t)((int32_t)*rise+l->tile_scale));
        }
    } else if (m.mask_with_flip&SLOPE) {
        *slope=m.mask_with_flip&SLOPE;
        do {
            --y;++*length;
            if (!mask_at(l,get,ctx,x,y,&m)) return false;
        } while (y>0&&(m.mask_with_flip&*slope));
        *rise=sign16((uint16_t)((int32_t)l->tile_scale*(*length-1)));
    } else {
        do {
            --y;++*length;
            if (!mask_at(l,get,ctx,x,y,&m)) return false;
        } while (y>0&&!(m.mask&(SLOPE|WALL)));
    }
    if (y<=0&&*rise>0) *rise=VOID_HEIGHT;
    return true;
}

static bool store_height(const MarvelCookedTileLayer *l,MarvelCookedMaskOfTile get,void *ctx,
                         MarvelCookedHeight *cells,int x,int y,int16_t height,uint32_t slope)
{
    MarvelCookedTileMask m;
    if (!mask_at(l,get,ctx,x,y,&m)) return false;
    MarvelCookedHeight *a=cells+(size_t)y*(size_t)l->width+(size_t)x;
    if (m.mask==PIT) {
        a->height=PIT_DEPTH;
        a->pit_detection_height=height;
        a->flag=PIT;
    } else {
        a->height=height;
        a->flag=FLOOR|slope;
    }
    return true;
}

bool marvel_cooked_heightmap(const MarvelCookedTileLayer *l,MarvelCookedMaskOfTile get,void *ctx,
                            MarvelCookedHeight *cells,size_t count)
{
    if (!l||!get||!cells||l->width<=0||l->height<=1||
        !marvel_cooked_string_equals(l->tileset_asset,"Editor\\collisionkit")||
        count!=(size_t)l->width*(size_t)l->height)
        return false;
    for (size_t i=0;i<count;++i) cells[i]=(MarvelCookedHeight){.flag=FLOOR};
    for (int x=0;x<l->width;++x) {
        int screen_y=l->height-1,world_y=screen_y;
        int16_t height=0;
        while (screen_y>0&&height!=VOID_HEIGHT) {
            int16_t rise;
            int count_y;
            uint32_t slope;
            if (!find_height(l,get,ctx,x,screen_y,&rise,&count_y,&slope)) return false;
            if (rise==VOID_HEIGHT) {height=rise;break;}
            height=sign16((uint16_t)((int32_t)height+rise));
            for (int i=0;i<count_y;++i,--screen_y) {
                if (!rise||slope) {
                    if (world_y<0||!store_height(l,get,ctx,cells,x,world_y,height,slope))
                        return false;
                    --world_y;slope=0;
                }
                cells[(size_t)screen_y*(size_t)l->width+(size_t)x].screen_space_height=height;
            }
        }
        for (int y=0;y<=world_y;++y)
            if (!store_height(l,get,ctx,cells,x,y,height,0))
                return false;
    }
    return true;
}


static bool i4_float(float x)
{
    return isfinite(x)&&(double)x>=(double)INT32_MIN&&(double)x<=(double)INT32_MAX;
}

static int clamp_index(int64_t a,int maximum)
{
    if (a<0) return 0;
    if (a>maximum) return maximum;
    return (int)a;
}

static bool query_ready(const MarvelCookedTileLayer *l,const MarvelCookedHeight *rows,size_t count)
{
    return l&&rows&&l->tile_scale>0&&l->width>0&&l->height>0&&
           count==(size_t)l->width*(size_t)l->height;
}

bool marvel_cooked_get_height(const MarvelCookedTileLayer *l,const MarvelCookedHeight *rows,
                              size_t count,float wx,float wy,MarvelCookedHeight *out)
{
    if (!out||!query_ready(l,rows,count)||!i4_float(wx)) return false;
    const float inverse_y=(float)((int32_t)l->height*l->tile_scale)-wy;
    if (!i4_float(inverse_y)) return false;
    const int x=clamp_index((int32_t)wx/l->tile_scale,l->width-1);
    const int y=clamp_index((int64_t)l->height-(int32_t)inverse_y/l->tile_scale,l->height-1);
    size_t slot=(size_t)y*(size_t)l->width+(size_t)x;
    if (y<l->height-1) {
        const float ax=(float)((int32_t)x*l->tile_scale),scale=(float)l->tile_scale;
        uint32_t flag=rows[slot].flag;
        float from_y,delta_y;
        bool slope_up=false;
        if (flag&4096u) {
            from_y=(float)((int32_t)y*l->tile_scale);
            delta_y=(from_y+scale)-from_y;
            slope_up=true;
        } else if (flag&8192u) {
            from_y=(float)((int32_t)(y+1)*l->tile_scale);
            delta_y=(from_y-scale)-from_y;
        } else {
            *out=rows[slot];
            return true;
        }
        const float delta_x=(ax+scale)-ax;
        const volatile float xstep=((wy-from_y)/delta_y)*delta_x;
        const float cross=xstep+ax;
        if (slope_up?cross>=wx:cross<=wx) slot+=(size_t)l->width;
    }
    *out=rows[slot];
    return true;
}
bool marvel_cooked_get_screen_height(const MarvelCookedTileLayer *l,const MarvelCookedHeight *rows,
                                     size_t count,float sx,float sy,float *out)
{
    if (!out||!query_ready(l,rows,count)) return false;
    const float xf=sx/(float)l->tile_scale,yf=sy/(float)l->tile_scale;
    if (!i4_float(xf)||!i4_float(yf)) return false;
    const int32_t x=(int32_t)xf,y=(int32_t)yf;
    *out=(x<0||y<0||x>=l->width||y>=l->height)?0.0f:
         (float)rows[(size_t)y*(size_t)l->width+(size_t)x].screen_space_height;
    return true;
}
