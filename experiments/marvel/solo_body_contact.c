#include "solo_body_contact.h"
#include <math.h>
#include <stddef.h>

static bool point_ok(MarvelRingPoint p)
{
    return p.x>-100000.0f && p.x<100000.0f && p.y>-100000.0f && p.y<100000.0f &&
           p.z>-100000.0f && p.z<100000.0f;
}
static bool body_ok(const MarvelSoloBody *b)
{
    return b && point_ok(b->p) && b->box.w>=2 && b->box.h>=2 && b->box.w<=1024 && b->box.h<=1024 &&
           b->box.x>=-1024 && b->box.x<=1024 && b->box.y>=-1024 && b->box.y<=1024;
}
static int index_clamp(int x,int lim) { return x<0 ? 0 : x>=lim ? lim-1 : x; }

bool marvel_body_snapshot(MarvelSoloBody *b)
{
    if (!body_ok(b)) return false;
    if (!b->enabled) return true;
    if (b->displaced_by_tick) b->previous=b->intermediate=b->p;
    b->terrain_collision=(MarvelRingPoint){0};
    b->terrain_flags=0;
    return true;
}
bool marvel_body_receive_motion(MarvelSoloBody *b,MarvelRingPoint p,MarvelRingPoint speed)
{
    if (!body_ok(b) || !point_ok(p) || !point_ok(speed)) return false;
    b->p=p;b->speed=speed;
    return true;
}

bool marvel_body_camera_clamp(MarvelSoloBody *b,const MarvelBodyCamera *c)
{
    if (!body_ok(b) || !c) return false;
    if (!c->enabled) return true; /* no DoCameraCollision call this world tick */
    b->camera_collision=(MarvelRingPoint){0};
    if (!(b->mask & MARVEL_BODY_CAMERA)) return true;
    if (c->bounds.x<-100000 || c->bounds.x>100000 || c->bounds.y<-100000 || c->bounds.y>100000 ||
        c->bounds.w<=0 || c->bounds.w>100000 || c->bounds.h<=0 || c->bounds.h>100000 ||
        b->camera_offset_x<-10000 || b->camera_offset_x>10000 ||
        b->camera_offset_y<-10000 || b->camera_offset_y>10000 ||
        !isfinite(c->actor_z) || !isfinite(c->follow_z) ||
        !isfinite(b->floor_height))
        return false;
    const int left=c->bounds.x+b->camera_offset_x,top=c->bounds.y+b->camera_offset_y;
    const int right=c->bounds.x+c->bounds.w-b->camera_offset_x;
    const int bottom=c->bounds.y+c->bounds.h-b->camera_offset_y;
    const float follow_delta=(c->has_follow_position?c->follow_z:c->actor_z)-b->p.z;
    float floor_z=fmaxf(0.0f,b->floor_height);
    if (floor_z>=32767.0f) floor_z=b->p.z;
    const float sy=(b->p.y-floor_z)-follow_delta;
    if (sy<=-1000000.0f || sy>=1000000.0f) return false;
    const int x=(int)b->p.x+b->box.x, y=(int)sy+b->box.y;
    if (x<left) b->camera_collision.x=(float)(left-x);
    else if (x+b->box.w>right) b->camera_collision.x=(float)(right-x-b->box.w);
    if (y<top && b->camera_top) b->camera_collision.y=(float)(top-y);
    else if (y+b->box.h>bottom && b->camera_bottom)
        b->camera_collision.y=(float)(bottom-y-b->box.h);
    if (b->camera_collision.x) b->p.x=floorf(b->p.x+b->camera_collision.x);
    if (b->camera_collision.y) b->p.y=floorf(b->p.y+b->camera_collision.y);
    return point_ok(b->p);
}

static int raw_height(const MarvelRingFlatHeight *g,int row)
{
    return (unsigned)row>=g->first_bottom_floor_row ? 0 : 32767;
}
static unsigned raw_flags(const MarvelRingFlatHeight *g,int row)
{
    return (unsigned)row>=g->first_bottom_floor_row ? 256u : 128u;
}
static bool stripe_columns(const MarvelRingFlatHeight *g,float low,float high)
{
    /* The raw index at the right hull edge can be the adjacent column, so
     * include it and both neighbor checks as well as the swept footprint. */
    return (int)low/(int)g->tile_scale-1 >= (int)g->first_columns_inclusive &&
           (int)high/(int)g->tile_scale+1 <= (int)g->last_columns_inclusive;
}
bool marvel_body_opening_terrain(MarvelSoloBody *b,const MarvelRingFlatHeight *g)
{
    if (!body_ok(b) || !point_ok(b->intermediate) || !g ||
        !g->tile_scale || g->tile_scale>1024 || !g->first_bottom_floor_row ||
        g->first_bottom_floor_row>=g->layer_rows || g->layer_rows>32767 ||
        g->layer_columns>32767 || g->first_columns_inclusive>g->last_columns_inclusive ||
        g->last_columns_inclusive>=g->layer_columns)
        return false;
    if (!(b->mask & MARVEL_BODY_PLAYFIELD)) return true;
    const int scale=(int)g->tile_scale,nrow=(int)g->layer_rows;
    const float left=(float)b->box.x,right=(float)(b->box.x+b->box.w);
    const float top=(float)b->box.y,height=(float)b->box.h;
    const MarvelRingPoint anchor=b->intermediate;
    MarvelRingPoint p=anchor;
    MarvelRingPoint d={b->p.x-p.x,b->p.y-p.y,b->p.z-p.z};
    const MarvelRingPoint original=d;
    const float length=(float)sqrt((double)((d.x*d.x+d.y*d.y)+d.z*d.z));
    const float fraction=length>(float)scale?fmaxf(.01f,fminf(1.0f,(float)(scale-1)/length)):1.0f;
    if (!stripe_columns(g,fminf(p.x,b->p.x)+left,fmaxf(p.x,b->p.x)+right))
        return false;
    bool stop_after_fraction=false;
    for (float elapsed=0.0f; length>0.0f && elapsed<1.0f && !stop_after_fraction; elapsed+=fraction) {
        const float total=fminf(1.0f,fraction+elapsed);
        const float sx=d.x*total;
        if (sx!=0.0f) p.x=anchor.x+sx;
        /* Uniform authenticated columns make X-axis neighbor heights
         * equal. Y/Z still scan each visited cell in the original order;
         * do not collapse columns after an in-scan wall correction. */
        for (unsigned axis=1;axis<=2;axis++) {
            const float step=(axis==1?d.y:d.z)*total;
            if (step==0.0f) continue;
            const MarvelRingPoint before=p;
            if (axis==1) p.y=anchor.y+step;
            else p.z=anchor.z+step;
            const float min_x=left+(d.x>0.0f?before.x:p.x);
            const float max_x=right+(d.x<0.0f?before.x:p.x);
            const float min_y=(d.y>0.0f?before.y:p.y)+top;
            const float max_y=((d.y<0.0f?before.y:p.y)+top)+height;
            const int first_x=index_clamp((int)(min_x/(float)scale),(int)g->layer_columns);
            const int last_x=index_clamp((int)ceil((double)(max_x/(float)scale))-1,(int)g->layer_columns);
            const int first_y=index_clamp((int)(min_y/(float)scale),nrow);
            const int last_y=index_clamp((int)ceil((double)(max_y/(float)scale))-1,nrow);
            for (int n=first_y;n<=last_y;n++) {
                const int row=original.y>0.0f?n:last_y-(n-first_y);
                for (int m=first_x;m<=last_x;m++) {
                    const int col=original.x<0.0f?last_x-(m-first_x):m;
                    const float tl=p.y+top;
                    float sample_x=(float)(col*scale+scale/2);
                    float sample_y=(float)(row*scale+scale/2);
                    if (col==first_x || (col!=last_x && original.x<0.0f)) sample_x=left+p.x;
                    else if (col==last_x || original.x>0.0f) sample_x=right+p.x;
                    if (row==first_y || (row!=last_y && original.y<0.0f)) sample_y=tl;
                    else if (row==last_y || original.y>0.0f) sample_y=tl+height;
                    MarvelRingTile tile;
                    if (!marvel_ring_read_flat_height((void *)g,sample_x,sample_y,&tile)) return false;
                    const float z=tile.height;
                    if (!(z>p.z)) continue;
                    if (axis==2) {
                        b->terrain_collision.z=p.z-z;
                        b->terrain_flags|=raw_flags(g,row);
                        if (d.z!=0.0f) p.z=z;
                        continue;
                    }
                    if (b->ignore_walls) continue;
                    const int other=row-(step>0.0f?1:-1);
                    if (other<0 || other>=nrow) return false; /* unrelated map edge */
                    if (raw_height(g,row)<=raw_height(g,other)) continue;
                    if (before.z>=(float)raw_height(g,row) && before.z>=(float)raw_height(g,other)) continue;
                    if (floorf(anchor.z)>=z && d.z<0.0f) continue;
                    float depth=step>0.0f?(float)(row*scale)-(tl+height):(float)((row+1)*scale)-tl;
                    if (step>0.0f ? depth>=0.0f : depth<=0.0f) continue;
                    if (fabsf(depth)>fabsf(step)) depth=-step;
                    d.y+=depth;
                    p.y+=depth;
                    if (fabsf(depth)>fabsf(b->terrain_collision.y)) {
                        b->terrain_collision.y+=depth;
                        b->terrain_flags|=raw_flags(g,row);
                    }
                    /* A wall halts further interpolation fractions, but not
                     * the remainder of this fraction's scan or its Z phase. */
                    stop_after_fraction=true;
                }
            }
        }
    }
    const float ymax=(float)(nrow*scale);
    /* Edges of the extraction are not tile boundaries. A true X map edge is
     * outside the supported stripe. Y uses the real Level01 dimensions. */
    if (b->wall_bound_y && (b->collide_with_tiles&131u)) {
        if (p.y+top<0.0f) {
            b->terrain_collision.y=-p.y-top;p.y+=b->terrain_collision.y;
            b->terrain_flags|=131u;
        }
        if (p.y+top+height>ymax) {
            b->terrain_collision.y=-(p.y+top+height-ymax);p.y+=b->terrain_collision.y;
            b->terrain_flags|=131u;
        }
    }
    if (!point_ok(p)) return false;
    b->p=b->intermediate=p;
    return true;
}

void marvel_body_finish_fallthrough(MarvelSoloBody *b)
{
    if (b) b->fall_through=b->fell_through=false;
}

bool marvel_body_post_terrain(MarvelSoloBody *b,MarvelRingReadHeight get,void *ctx,int scale)
{
    if (!body_ok(b)||!get||scale<1) return false;
    if (!b->displaced_by_tick) b->previous=b->intermediate=b->p;
    const int l=b->box.x+1,t=b->box.y+1,r=l+b->box.w-3,d=t+b->box.h-3;
    const int w=b->box.w-2,h=b->box.h-2;
    const int vx[5]={l+w/2,l,r,l,r},vy[5]={t+h/2,t,t,d,d};
    float z=0.0f;
    const unsigned first=(w>scale||h>scale)?0u:1u;
    for (unsigned i=first;i<5;i++) {
        MarvelRingTile tile;
        if (!get(ctx,b->p.x+(float)vx[i],b->p.y+(float)vy[i],&tile) || !isfinite(tile.height)) return false;
        if ((!i && !first) || tile.height>z) z=tile.height;
    }
    b->floor_height=fminf(z,b->p.z);
    b->floor_ignoring_pits=fmaxf(b->floor_height,0.0f);
    return true;
}

bool marvel_body_going_toward_floor(const MarvelSoloBody *b)
{
    return b && (!b->has_scene || !b->displacement_enabled || b->speed.z<=0.0f);
}
bool marvel_body_is_on_ground(const MarvelSoloBody *b)
{
    return b && b->time_off_ground<=.03f && marvel_body_going_toward_floor(b);
}
bool marvel_body_update_ground_detection(MarvelSoloBody *b,float dt)
{
    if (!b || !isfinite(dt) || dt<0.0f) return false;
    if (!b->displacement_enabled || !b->has_scene) return true;
    if (b->terrain_collision.z<0.0f && !b->fall_through && marvel_body_going_toward_floor(b))
        b->time_off_ground=0.0f;
    else b->time_off_ground+=dt;
    return true;
}
bool marvel_body_has_collided_on_z(const MarvelSoloBody *b)
{
    if (!b || b->terrain_collision.z==0.0f) return false;
    const bool collision_positive=b->terrain_collision.z>0.0f, cap_negative=b->max_speed.z<0.0f;
    return collision_positive==cap_negative || b->speed.z!=b->p.z-b->previous.z;
}
bool marvel_body_pair_may_collide(const MarvelSoloBody *a,const MarvelSoloBody *b)
{
    return a && b && a!=b && a->enabled && b->enabled && (a->mask&b->type)!=0;
}
