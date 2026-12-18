#include "marvel_camblock_midpoint.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>

/* Preserve the two f32 products before add (FNA Vector2.Dot/LengthSquared). */
static float dot(float x,float y,float u,float v)
{
    const volatile float a=x*u,b=y*v;
    return a+b;
}

MarvelCamblockMidpointStatus marvel_camblock_midpoint(const StageCamera *cam,Rect zone,
                                                       float *ratio)
{
    if(!cam||!ratio||cam->waypointCount<2||cam->waypointCount>CAMERA_MAX_WAYPOINTS||
       !isfinite(cam->pathLength)||cam->pathLength<=0.f||zone.w<=0||zone.h<=0||
       (int64_t)zone.x+zone.w>INT_MAX||(int64_t)zone.y+zone.h>INT_MAX)
        return MARVEL_CAMBLOCK_MIDPOINT_INVALID;
    /* The source Rectangle.Center truncates integer half-size before adding. */
    const float x=(float)(zone.x+zone.w/2),y=(float)(zone.y+zone.h/2);
    float walked=0.f,best=FLT_MAX,along=0.f;
    bool found=false;
    for(int i=1;i<cam->waypointCount;++i) {
        const float ax=cam->waypoints[i-1][0],ay=cam->waypoints[i-1][1];
        const float dx=cam->waypoints[i][0]-ax,dy=cam->waypoints[i][1]-ay;
        const float len=cam->segments[i-1].length,den=dot(dx,dy,dx,dy);
        if(!isfinite(den)||!isfinite(len)||len<0.f||((den==0.f)!=(len==0.f)))
            return MARVEL_CAMBLOCK_MIDPOINT_INVALID;
        /* A coincident segment yields NaN in the source and cannot win. */
        if(den>0.f) {
            const float n=dot(x-ax,y-ay,dx,dy);
            if(!isfinite(n)) return MARVEL_CAMBLOCK_MIDPOINT_INVALID;
            const float raw=n/den;
            if(raw>=0.f&&raw<=1.05f) {
                const float t=raw>1.f?1.f:raw;
                const volatile float ox=dx*t,oy=dy*t,step=len*t;
                const float ex=x-(ax+ox),ey=y-(ay+oy);
                const float distance=dot(ex,ey,ex,ey);
                if(!isfinite(distance)) return MARVEL_CAMBLOCK_MIDPOINT_INVALID;
                if(distance<best) {
                    best=distance;
                    along=walked+step;
                    found=true;
                }
            }
        }
        walked+=len;
        if(!isfinite(walked)) return MARVEL_CAMBLOCK_MIDPOINT_INVALID;
    }
    if(walked!=cam->pathLength) return MARVEL_CAMBLOCK_MIDPOINT_INVALID;
    *ratio=found?along/cam->pathLength:-FLT_MAX;
    return found?MARVEL_CAMBLOCK_MIDPOINT_FOUND:MARVEL_CAMBLOCK_MIDPOINT_NO_PROJECTION;
}
