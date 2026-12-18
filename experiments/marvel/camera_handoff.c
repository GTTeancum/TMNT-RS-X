#include "camera_handoff.h"

#include <float.h>
#include <limits.h>
#include <math.h>

static bool valid_path(MarvelCameraPath path)
{
    return isfinite(path.start_x) && isfinite(path.end_x) && isfinite(path.path_y) &&
           isfinite(path.end_x - path.start_x) && path.end_x > path.start_x &&
           path.width > 24 && path.height > 24;
}

static float ratio_at(MarvelCameraPath p, float x, bool flat_release)
{
    const float d = p.end_x - p.start_x;
    const float dx = x - p.start_x;
    const float t = flat_release ? dx/d : (dx*d)/(d*d);
    if (!flat_release && !(t >= 0.0f && t <= 1.05f))
        return -FLT_MAX;
    return fmaxf(0.0f,fminf(t,1.0f));
}

static bool safe_world_int(int64_t v)
{
    return v >= INT_MIN && v <= INT_MAX;
}

bool marvel_camera_geometry(MarvelCameraPath p,int bx,int by,int x,int y,int w,int h,
                            int point,MarvelCameraBlockGeometry *out)
{
    int64_t left, top, right, bottom;
    int hx, hy, i;
    float cx, corner, tmp, path_a, path_b, sample;
    if (!out || !valid_path(p) || point < 0 || point > 2)
        return false;
    if (!x && !y && !w && !h) {
        w=p.width;
        h=p.height;
    }
    if (w < p.width || h < p.height)
        return false; /* Source accepts other geometries; this seam is the full-view route. */
    left=(int64_t)bx+x; top=(int64_t)by+y;
    right=left+w; bottom=top+h;
    if (!safe_world_int(left) || !safe_world_int(top) ||
        !safe_world_int(right) || !safe_world_int(bottom))
        return false;
    *out=(MarvelCameraBlockGeometry){0};
    cx=(float)(left+w/2);
    out->trigger_point=point;
    out->midpoint_ratio=ratio_at(p,cx,false);
    sample=cx;
    if (point != 1) {
        const float edges[3]={(float)right,(float)left,(float)right};
        corner=ratio_at(p,(float)left,false) < out->midpoint_ratio ? (float)left : cx;
        for (i=0;i<3;i++) {
            tmp=ratio_at(p,edges[i],false);
            if (tmp >= 0.0f && tmp < out->midpoint_ratio)
                corner=edges[i];
        }
        {
            const float blend=(cx-corner)*.66f;
            sample=corner+blend;
        }
    }
    out->trigger_ratio=ratio_at(p,sample,false);
    path_a=ratio_at(p,(float)(left+p.width/2),false);
    path_b=ratio_at(p,(float)(right-p.width/2),false);
    out->path_min=fminf(1.0f,fminf(path_a,path_b));
    out->path_max=fmaxf(-1.0f,fmaxf(path_a,path_b));
    hx=p.width/2-12;
    hy=p.height/2-12;
    out->inset_left=(int)(left+hx); out->inset_right=(int)(right-hx);
    out->inset_top=(int)(top+hy); out->inset_bottom=(int)(bottom-hy);
    return true;
}

bool marvel_camera_handoff_init(MarvelCameraHandoff *s,MarvelCameraPath path,
                               MarvelCameraBlockGeometry next,float delay,
                               uint32_t camera,uint32_t prior,uint32_t next_id)
{
    if (!s || !valid_path(path) || !camera || !prior || !next_id || prior == next_id ||
        !isfinite(delay) || delay < 0.0f || next.trigger_point < 0 || next.trigger_point > 2 ||
        !isfinite(next.trigger_ratio) || !isfinite(next.midpoint_ratio) ||
        next.inset_left >= next.inset_right || next.inset_top >= next.inset_bottom)
        return false;
    *s=(MarvelCameraHandoff){0};
    s->path=path; s->next=next; s->next_delay=delay;
    s->camera_id=camera; s->prior_id=prior; s->next_id=next_id; s->owns=prior;
    return true;
}

MarvelCameraEvent marvel_camera_handoff_observe(MarvelCameraHandoff *s,MarvelCameraObservation o)
{
    MarvelCameraEvent e={0};
    if (!s || !s->camera_id || o.active_camera != s->camera_id ||
        (s->observed_camera_tick && o.serial <= s->last_camera_tick))
        return e;
    s->last_camera_tick=o.serial;
    s->observed_camera_tick=true;
    if (s->phase == MARVEL_CAMERA_WITH_PRIOR && s->owns == o.observed_owner) {
        if (o.authority && o.observed_block_fsm_done && !o.observed_never_unlock &&
            isfinite(o.camera_center_x) && isfinite(o.camera_center_y)) {
            e.kind=MARVEL_CAMERA_REPROJECT_AND_UPDATE_GROUP; e.block_id=s->prior_id;
            e.path_ratio=ratio_at(s->path,o.camera_center_x,true);
            e.projected_center_x=s->path.start_x+
                                 (s->path.end_x-s->path.start_x)*e.path_ratio;
            e.projected_center_y=s->path.path_y;
            s->phase=MARVEL_CAMERA_RELEASE_PENDING;
        }
        return e; /* Release and head check cannot share one camera observation. */
    }
    if (s->phase == MARVEL_CAMERA_UNOWNED && !o.observed_owner &&
        !o.cutscene_takes_camera && !o.cheat_blocks_acquisition &&
        (s->next.trigger_point == 2 ||
         (isfinite(o.live_path_ratio) && o.live_path_ratio>=0 && o.live_path_ratio<=1 &&
          s->next.trigger_ratio < o.live_path_ratio))) {
        /* TriggerBlock itself checks authority: adapter may reject. BeatEmUpCamera
         * removes the candidate after making the call, even on rejection. */
        s->phase=MARVEL_CAMERA_ACQUIRE_PENDING;
        e.kind=MARVEL_CAMERA_REQUEST_NEXT; e.block_id=s->next_id;
    }
    return e;
}

MarvelCameraEvent marvel_camera_handoff_release(MarvelCameraHandoff *s,uint32_t camera,
                                               uint32_t still_owns,bool group_updated)
{
    if (!s || s->phase != MARVEL_CAMERA_RELEASE_PENDING ||
        camera != s->camera_id || still_owns != s->prior_id || !group_updated)
        return (MarvelCameraEvent){0};
    s->phase=MARVEL_CAMERA_UNOWNED;
    s->owns=0;
    return (MarvelCameraEvent){.kind=MARVEL_CAMERA_RELEASED,.block_id=s->prior_id};
}

MarvelCameraEvent marvel_camera_handoff_acquisition(MarvelCameraHandoff *s,uint32_t camera,
                                                   uint32_t requested,bool acquired)
{
    if (!s || s->phase != MARVEL_CAMERA_ACQUIRE_PENDING ||
        camera != s->camera_id || requested != s->next_id)
        return (MarvelCameraEvent){0};
    if (!acquired) {
        s->phase=MARVEL_CAMERA_CANDIDATE_REJECTED;
        return (MarvelCameraEvent){.kind=MARVEL_CAMERA_CONSUMED_REJECTED,.block_id=s->next_id};
    }
    s->owns=s->next_id;
    s->phase=MARVEL_CAMERA_ACTIVATING;
    return (MarvelCameraEvent){.kind=MARVEL_CAMERA_ACQUIRED_NEXT,.block_id=s->next_id};
}

MarvelCameraEvent marvel_camera_handoff_block_tick(MarvelCameraHandoff *s,uint32_t camera,
                                                  uint32_t owner,bool authority,float dt,
                                                  float x,float y,float ratio)
{
    if (!s || s->phase != MARVEL_CAMERA_ACTIVATING || camera != s->camera_id ||
        owner != s->next_id || s->owns != owner || !authority || !isfinite(dt) || dt < 0 ||
        !isfinite(x) || !isfinite(y) || !isfinite(ratio))
        return (MarvelCameraEvent){0};
    if (s->next_delay > 0.0f) {
        s->next_delay -= dt;
        return (MarvelCameraEvent){0};
    }
    x=truncf(x); y=truncf(y);
    if (s->next.trigger_point != 2 && ratio != s->next.midpoint_ratio &&
        !(x >= s->next.inset_left && x < s->next.inset_right &&
          y >= s->next.inset_top && y < s->next.inset_bottom))
        return (MarvelCameraEvent){0};
    s->phase=MARVEL_CAMERA_WAVES;
    return (MarvelCameraEvent){.kind=MARVEL_CAMERA_START_NEXT_WAVES,.block_id=s->next_id};
}
