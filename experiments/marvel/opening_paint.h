/* Portable MOA1 reader and paint core extracted unchanged in logic from
 * the host-proven opening_live.c. This private fixture is source-only. */
#ifndef MARVEL_OPENING_PAINT_H
#define MARVEL_OPENING_PAINT_H
#include "opening_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { OPENING_PAINT_W=480, OPENING_PAINT_H=270, OPENING_PAINT_POSES=16 };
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

static Art *load_art(FILE *f, const OpeningRuntimeConfig *cfg)
{
    const OpeningClip *cc[]={&cfg->hero_idle,&cfg->hero_light,&cfg->hero_hurt,
        &cfg->bug_idle,&cfg->bug_light,&cfg->bug_hurt,
        &cfg->wall_clips[1],&cfg->wall_clips[2],&cfg->wall_clips[3],
        &cfg->wall_clips[4],&cfg->wall_clips[5],&cfg->wall_clips[6],
        &cfg->ko_clips[1],&cfg->ko_clips[2],&cfg->ko_clips[3],&cfg->ko_clips[4]};
    unsigned char b[12], row[OPENING_PAINT_W*4];
    unsigned px=0;
    if (sizeof(float)!=4 || !exact(f,b,10) || memcmp(b,"MOA1",4) ||
        u16(b+4)!=OPENING_PAINT_POSES || u16(b+6)!=OPENING_PAINT_W || u16(b+8)!=OPENING_PAINT_H) return NULL;
    Art *a=calloc(1,sizeof *a);
    if(!a) return NULL;
    for(unsigned y=0;y<OPENING_PAINT_H;++y) {
        if(!exact(f,row,sizeof row)) goto bad;
        for(unsigned x=0;x<OPENING_PAINT_W;++x) {
            if(row[x*4+3]!=255) goto bad;
            a->ground[y*OPENING_PAINT_W+x]=rgba(row+x*4);
        }
    }
    for(unsigned c=0;c<OPENING_PAINT_POSES;++c) {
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

static int draw(uint32_t *pixels,const Art *a, bool visible, bool bug, enum OpeningPose pose,
                unsigned frame, OpeningVec3 p, bool left, int camera_x, int camera_y)
{
    if (!visible) return 0;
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
                n+=v!=*d;
                *d=v;
            }
        }
    }
    return (int)n;
}

static int actor(uint32_t *pixels,const Art *a, const OpeningWitness *w, const OpeningCameraRect *c,bool bug)
{
    if(!bug && w->hero_pose==OPENING_POSE_DOWN) return 0; /* No player-life presentation. */
    return draw(pixels,a,bug?w->bug_visible:w->hero_spawned,bug,bug?w->bug_pose:w->hero_pose,
        bug?w->bug_attack_frame:w->hero_attack_frame,bug?w->bug:w->hero,
        bug?w->bug_face_left:w->hero_face_left,c->left,c->top);
}

static bool opening_paint(uint32_t *out,const Art *a,const OpeningWitness *w,
                          const OpeningCameraRect *camera)
{
    memcpy(out,a->ground,sizeof a->ground);
    bool bug_back=w->bug.y<=w->hero.y;
    return actor(out,a,w,camera,bug_back)>=0 && actor(out,a,w,camera,!bug_back)>=0;
}
#endif
