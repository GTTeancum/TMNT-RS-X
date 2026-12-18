/* Portable MOA1 reader and paint core extracted unchanged in logic from
 * the host-proven opening_live.c. This private fixture is source-only. */
#ifndef MARVEL_OPENING_PAINT_H
#define MARVEL_OPENING_PAINT_H
#include "opening_runtime.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { OPENING_PAINT_W=480, OPENING_PAINT_H=270, OPENING_PAINT_BASE_POSES=16, OPENING_PAINT_POSES=17 };
typedef struct Sprite { unsigned w,h; int x,y; unsigned char *rgba; } Sprite;
typedef struct Clip { unsigned count; Sprite frames[OPENING_CLIP_LIMIT]; } Clip;
typedef struct Art { uint32_t ground[OPENING_PAINT_W*OPENING_PAINT_H]; Clip clips[OPENING_PAINT_POSES]; } Art;

static uint16_t u16(const unsigned char *b)
{
    return (uint16_t)(b[0] | b[1] << 8);
}
static int s16(const unsigned char *b)
{
    unsigned u=u16(b);
    return u>=32768 ? (int)u-65536 : (int)u;
}
static float f32(const unsigned char *b)
{
    uint32_t v=b[0] | (uint32_t)b[1]<<8 | (uint32_t)b[2]<<16 | (uint32_t)b[3]<<24;
    float f;
    memcpy(&f,&v,sizeof f);
    return f;
}
static uint32_t rgba(const unsigned char *p)
{
    return UINT32_C(0xff000000) | (uint32_t)p[0]<<16 | (uint32_t)p[1]<<8 | p[2];
}
static bool exact(FILE *f, void *out, size_t n) { return fread(out,1,n,f)==n; }

static void art_free(Art *a)
{
    if (!a) return;
    for(unsigned c=0;c<OPENING_PAINT_POSES;++c)
        for(unsigned j=0;j<OPENING_CLIP_LIMIT;++j) free(a->clips[c].frames[j].rgba);
    free(a);
}

static bool paint_timing_equal(const OpeningClip *a,const OpeningClip *b)
{
    if(a->count!=b->count) return false;
    for(unsigned i=0;i<a->count;++i) if(a->duration[i]!=b->duration[i]) return false;
    return true;
}

static Art *load_art(FILE *f, const OpeningRuntimeConfig *cfg)
{
    const OpeningClip *cc[]={&cfg->hero_idle,&cfg->hero_light,&cfg->hero_hurt,
        &cfg->bug_idle,&cfg->bug_light,&cfg->bug_hurt,
        &cfg->wall_clips[1],&cfg->wall_clips[2],&cfg->wall_clips[3],
        &cfg->wall_clips[4],&cfg->wall_clips[5],&cfg->wall_clips[6],
        &cfg->ko_clips[1],&cfg->ko_clips[2],&cfg->ko_clips[3],&cfg->ko_clips[4],
        &cfg->bug_guard_clip};
    const unsigned n=cfg->enable_reactive_guard?OPENING_PAINT_POSES:OPENING_PAINT_BASE_POSES;
    if(cfg->continue_after_wall && (!paint_timing_equal(&cfg->drop_fall,&cfg->wall_clips[5]) ||
        !paint_timing_equal(&cfg->drop_land,&cfg->wall_clips[6]))) return NULL;
    unsigned char b[12], row[OPENING_PAINT_W*4];
    unsigned px=0;
    if (sizeof(float)!=4 || !exact(f,b,10) || memcmp(b,"MOA1",4) ||
        u16(b+4)!=n || u16(b+6)!=OPENING_PAINT_W || u16(b+8)!=OPENING_PAINT_H) return NULL;
    Art *a=calloc(1,sizeof *a);
    if(!a) return NULL;
    for(unsigned y=0;y<OPENING_PAINT_H;++y) {
        if(!exact(f,row,sizeof row)) goto bad;
        for(unsigned x=0;x<OPENING_PAINT_W;++x) {
            if(row[x*4+3]!=255) goto bad;
            a->ground[y*OPENING_PAINT_W+x]=rgba(row+x*4);
        }
    }
    for(unsigned c=0;c<n;++c) {
        if(!exact(f,b,2)) goto bad;
        const unsigned count=u16(b);
        if (!count || count>OPENING_CLIP_LIMIT || count!=cc[c]->count) goto bad;
        a->clips[c].count=count;
        for(unsigned j=0;j<count;++j) {
            if(!exact(f,b,12)) goto bad;
            const unsigned w=u16(b),h=u16(b+2);
            const int x=s16(b+4),y=s16(b+6);
            if(!w||w>256||!h||h>256||x<-256||x>256||y<-256||y>256 ||
               f32(b+8)!=cc[c]->duration[j] || (px+=w*h)>2000000) goto bad;
            Sprite *s=&a->clips[c].frames[j];
            *s=(Sprite){w,h,x,y,malloc((size_t)w*h*4)};
            if (!s->rgba || !exact(f,s->rgba,(size_t)w*h*4)) goto bad;
        }
    }
    if(fgetc(f)!=EOF || ferror(f)) goto bad;
    return a;
bad:
    art_free(a);
    return NULL;
}

static uint32_t over(const unsigned char *s,uint32_t d)
{
    const unsigned a=s[3];
    if(a==255) return rgba(s);
    unsigned r=(s[0]*a+((d>>16)&255)*(255-a)+127)/255;
    unsigned g=(s[1]*a+((d>>8)&255)*(255-a)+127)/255;
    unsigned b=(s[2]*a+(d&255)*(255-a)+127)/255;
    return UINT32_C(0xff000000)|(uint32_t)r<<16|(uint32_t)g<<8|b;
}

static int draw(uint32_t *pixels,uint8_t *owner,unsigned identity,const Art *a,
                bool bug,enum OpeningPose pose,
                unsigned frame, OpeningVec3 p, bool left, int camera_x, int camera_y)
{
    if(!isfinite(p.x)||!isfinite(p.y)||!isfinite(p.z)||
        fabsf(p.x)>16000||fabsf(p.y)>16000||fabsf(p.z)>16000||
        (unsigned)pose>(unsigned)OPENING_POSE_BLOCK) return -1;
    const unsigned i=bug ? (unsigned)pose+3 : (unsigned)pose;
    if (i>=OPENING_PAINT_POSES || (!bug && i>=3) || frame>=a->clips[i].count) return -1;
    const Sprite *s=&a->clips[i].frames[frame];
    const int x=(int)p.x-camera_x+(left ? -s->x-(int)s->w : s->x);
    const int y=(int)(p.y-p.z)-camera_y+s->y;
    unsigned n=0;
    for(unsigned j=0;j<s->h;++j) {
        const int ty=y+(int)j;
        if ((unsigned)ty>=OPENING_PAINT_H) continue;
        for(unsigned k=0;k<s->w;++k) {
            const int tx=x+(int)k;
            if ((unsigned)tx>=OPENING_PAINT_W) continue;
            const unsigned sx=left ? s->w-1-k : k;
            const unsigned char *q=s->rgba+4*(j*s->w+sx);
            if(q[3]) {
                uint32_t *d=&pixels[ty*OPENING_PAINT_W+tx], v=over(q,*d);
                if(v!=*d) {
                    ++n;
                    if(owner) owner[ty*OPENING_PAINT_W+tx]=(uint8_t)identity;
                }
                *d=v;
            }
        }
    }
    return (int)n;
}

/* Lowest world Y draws first; stable foe identity order for equal Y and
 * the hero draws last on a tie, preserving the opening fixture's rule.
 * This is the fixed-crop depth policy, not the complete retail compositor. */
typedef struct OpeningDrawActor {
    OpeningVec3 p;
    enum OpeningPose pose;
    unsigned identity,frame;
    bool face_left;
} OpeningDrawActor;

static bool opening_paint_snapshot(uint32_t *out,uint8_t *owner,const Art *a,
                                   const OpeningWitness *w,const OpeningCameraRect *camera)
{
    OpeningDrawActor picks[OPENING_FOE_LIMIT+1];
    unsigned n=0,ids=0;
    for(unsigned j=0;j<OPENING_FOE_LIMIT;++j) {
        const OpeningFoeWitness *f=&w->foes[j];
        if(!f->visible) continue;  /* active, HP and blocking are NOT visibility */
        if(f->identity<2||f->identity>=2+OPENING_FOE_LIMIT||
           (ids&(1u<<f->identity))||!isfinite(f->position.y)) return false;
        ids|=1u<<f->identity;
        picks[n++]=(OpeningDrawActor){f->position,f->pose,f->identity,f->frame,f->face_left};
    }
    if(w->hero_spawned&&w->hero_pose!=OPENING_POSE_DOWN) {
        if(!isfinite(w->hero.y)) return false;
        picks[n++]=(OpeningDrawActor){w->hero,w->hero_pose,1,w->hero_attack_frame,w->hero_face_left};
    }
    for(unsigned i=1;i<n;++i) {
        OpeningDrawActor p=picks[i];
        unsigned j=i, key=p.identity==1?OPENING_FOE_LIMIT+2:p.identity;
        while(j) {
            OpeningDrawActor q=picks[j-1];
            unsigned old=q.identity==1?OPENING_FOE_LIMIT+2:q.identity;
            if(q.p.y<p.p.y || (q.p.y==p.p.y && old<key)) break;
            picks[j--]=q;
        }
        picks[j]=p;
    }
    memcpy(out,a->ground,sizeof a->ground);
    if(owner) memset(owner,0,(size_t)OPENING_PAINT_W*OPENING_PAINT_H);
    for(unsigned i=0;i<n;++i) {
        OpeningDrawActor p=picks[i];
        if(draw(out,owner,p.identity,a,p.identity!=1,p.pose,p.frame,p.p,p.face_left,
                camera->left,camera->top)<0) return false;
    }
    return true;
}

#endif
