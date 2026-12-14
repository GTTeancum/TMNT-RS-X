/* SPDX-License-Identifier: GPL-3.0-or-later */
/* GPL-3.0-or-later. Experimental whole-top-frame ownership for the actual
 * 3DS engine. The cached CPU fallback preserves the original ordered draws. No change to engine draw order,
 * data/logic/input/audio rate or to the offscreen/bottom-screen APIs. */
#include "driver.h"
#include "cache-trim.h"
#include "whole-api.h"
#include "fractional.h"
#include "tile-upload.h"
#include "patch-tiles.h"
#include "pal-lease.h"
#include "fallback-bucket.h"
#include "patch-telemetry.h"
#ifndef TMNX_GPU_MULTIREGION
#error "Select the separately built NV2A multiregion platform option explicitly"
#endif
#ifdef TMNX_GPU_QA_PARTIAL
#error "Unqualified fractional hardware rounding is not an ordinary feature"
#endif
static TwgPatchCounters patchCounters;
void tmnxWholePatchTelemetry(TwgPatchCounters *out){if(out)*out=patchCounters;}

_Static_assert(sizeof(((TwgCounters*)0)->reason)/sizeof(uint32_t)==TMNX_OLD_REASON_CAPACITY,
  "Shared counter object layout is ABI-frozen");
_Static_assert(offsetof(TwgCounters,reason)==96 && offsetof(TwgCounters,min_phys_free)==144 &&
 offsetof(TwgCounters,resident_high)==148 && sizeof(TwgCounters)==152,
 "Existing observer links must copy the unchanged object ABI");

enum { WMAX=224, WS=160, WT=128, WKEEP=8<<20, WCAP=6<<20, MW=256 };
typedef struct { Draw draw; C3D_Tex descriptor; uint16_t state,pal; } WDraw;
typedef struct {
  const void *ptr; TmxTexBacking backing; C3D_Tex shape; uint32_t id,age,bytes,count,used[8],colors[256];
  uint8_t *nv; bool bad,selected;
} WTex;
static struct {
  bool frame, collecting, dirtyGPU, failed, started, flushing;
  uint64_t rt; unsigned nc,ns,np,seq,age,bytes, rejected;
  uint32_t clear;
  WDraw cmd[WMAX]; State state[WS]; uint32_t pal[WS][256];
  unsigned palToken[WS], palSerial;
  WTex tex[WT];
  TwgCounters total;
} wgpu;
/* Cache keys are content-derived and compared in full. No timestamp-only
   identity. Pixel generation cannot change while a command is borrowing it. */
typedef struct {
  bool valid; uint32_t hash,texid,color,weight; int tint;
  C3D_TexEnv env[3];
  uint32_t input[256], output[256];
  WFrac partial;
} WMaterial;
static WMaterial wmat[MW];
static NvlQueued wq[NVL_VERTEX_COMMANDS];
static uint32_t wpal[NVL_PALETTES][256];
static uint16_t wslot[MW];
static unsigned wn, wp;
typedef struct {
  /* Packed scalar geometry only; no C padding in logic key. Includes
     screen clipping, UV layout/flags and texture extents. */
  float coord[10];
  int edge[4];
  unsigned dim,flags;
} WGeomKey;
typedef struct {WGeomKey key;float u0,v0,u1,v1;WCrop crop;bool valid;} WGeom;
static WGeom wgeom[256];
typedef struct { unsigned texture; WCrop region; WFrac surviving; bool valid,safe; } WCachedFraction;
static WCachedFraction wfracCache[64];
static unsigned wscanCredit;
static NvlSeed wseed;
static uint32_t *hiddenPatch;
static uint8_t *wsolid;
static bool wseedable;
static uint32_t wargb(uint32_t c){return (c&0xff00ff00u)|((c>>16)&255u)|((c&255u)<<16);}
static unsigned waxis(unsigned v,unsigned width,unsigned height,bool y){
  unsigned bit=1,out=0;
  for(unsigned k=1;k<width||k<height;k<<=1){
    if(k<width){if(!y&&(v&k))out|=bit;bit<<=1;}
    if(k<height){if(y&&(v&k))out|=bit;bit<<=1;}
  }return out;
}
static void wclearCpu(uint32_t *color,uint32_t *depth,unsigned n,uint32_t c){
  for(unsigned i=0;i<n;i++)color[i]=c;
  memset(depth,0,n*sizeof(*depth));boundCleared(top);
}
static void wrecover(void){
  if(!wgpu.dirtyGPU||!top)return;
  ++wgpu.total.readbacks;
  if(nvl_whole_read(top->frameBuf.colorBuf,(uint32_t*)top->depth))boundInvalidate(top);
  else { /* Driver failure on explicit read, do not keep displaying stale GPU pages. */
     wgpu.failed=true;tmnxWholeCpuScanout();
     wclearCpu(top->frameBuf.colorBuf,(uint32_t*)top->depth,400u*240u,0);
  }
  wgpu.dirtyGPU=false;
}
static void wreplay(void){
  if(!wgpu.collecting)return;
  wgpu.collecting=false;
  State base=s; uint32_t saved[256];memcpy(saved,palette,sizeof saved);
  const uint8_t *baseKey=palKey;C3D_RenderTarget *old=target;target=top;
  wclearCpu(top->frameBuf.colorBuf,(uint32_t*)top->depth,400u*240u,wgpu.clear);
  unsigned oldState=UINT32_MAX,oldPal=UINT32_MAX;
  for(unsigned i=0;i<wgpu.nc;i++){
    WDraw *j=wgpu.cmd+i;Draw d=j->draw;
    d.texture=j->draw.texture?&j->descriptor:NULL;
    if(oldState!=j->state){oldState=j->state;s=wgpu.state[j->state];}
    if(oldPal!=j->pal){
      oldPal=j->pal;palKey=oldPal?(const uint8_t *)wgpu.pal[oldPal-1]:NULL;
      if(oldPal) memcpy(palette,palKey,sizeof palette);
    }
    paint(&d);tmnxAudioServiceDuringDraw();
  }
  s=base;palKey=baseKey;memcpy(palette,saved,sizeof saved);target=old;
  wgpu.nc=wgpu.np=wgpu.ns=0;
}
static int wflush(void){
  if(!wgpu.collecting||target!=top)return 0;
  if(queued>WMAX-wgpu.nc||wgpu.ns==WS||wgpu.np==WS){wreplay();wgpu.rejected=1;return 0;}
  unsigned k=wgpu.ns++,p=0;wgpu.state[k]=s;
  if(palKey){
    if(!wgpu.np||wgpu.palToken[wgpu.np-1]!=wgpu.palSerial){
      p=wgpu.np++;wgpu.palToken[p]=wgpu.palSerial;memcpy(wgpu.pal[p],palette,sizeof palette);
    }
    p=wgpu.np;
  }
  for(unsigned i=0;i<queued;i++){
    Draw *d=queue+i; WDraw *j=wgpu.cmd+wgpu.nc++;
    j->draw=*d;j->state=k;j->pal=p;if(d->texture)j->descriptor=*d->texture;
  }return 1;
}
/* Current 3DS loaders asynchronously decode *new* owners only, retire them
   in main's dataDecodeFinish before a draw is observed. Every mutator of an
   existing borrowed owner is called before modification / free. */
void tmnxWholeBeforeTexture(const void *p){
  if(!p||!wgpu.collecting)return;
  if(!wgpu.flushing){wgpu.flushing=true;C2D_Flush();wgpu.flushing=false;}
  for(unsigned i=0;i<wgpu.nc;i++)if(wgpu.cmd[i].draw.texture&&wgpu.cmd[i].descriptor.data==p){
    wreplay();wgpu.rejected=2;break;
  }
}
static void wchanged(TmxTexBacking change){
  if(!change.a.at||!change.a.n)return;
  for(unsigned i=0;i<WT;i++){
    WTex*t=wgpu.tex+i;
    if(t->ptr&&tmxTexTouches(t->backing,change)){
      if(t->nv){nvl_drv_free(t->nv);wgpu.bytes-=t->bytes;}
      *t=(WTex){0};
    }
  }
}
void tmnxWholeChanged(const void *p,unsigned n){wchanged(tmxTexDense(p,n));}
void tmnxWholeOwnerChanged(const void*p,unsigned logicalBytes){
  wchanged(tmnxDescribeTexBacking(p,logicalBytes));
}
static bool wshape(const C3D_Tex*t){
  if(!t||!t->data||t->width<8||t->height<8||t->width>1024||t->height>1024||
    (t->width&(t->width-1))||(t->height&(t->height-1)))return false;
  unsigned n=(unsigned)t->width*t->height;
  switch(t->fmt){
  case GPU_L4:n/=2;break;
  case GPU_L8:case GPU_A8:break;
  case GPU_RGBA4:case GPU_RGBA5551:n*=2;break;
  default:return false;
  }return t->size==n;
}
static void wdrop(WTex*t){
  if(t->nv){wgpu.bytes-=t->bytes;nvl_drv_free(t->nv);}
  *t=(WTex){0};
}
/* Raw pixels, palettes, VBOs and display pages never enter this list.
   A draw's GPU texture remains pinned through the command queue's fence. */
#ifdef TMNX_GPU_ADMISSION_TRIM
static unsigned wroom(void *unused){(void)unused;return nvl_drv_room();}
static bool wdropOldestIdle(void *unused){
  (void)unused;WTex *best=NULL;
  for(unsigned i=0;i<WT;i++){
    WTex *t=wgpu.tex+i;
    if(t->nv&&!t->selected&&(!best||t->age<best->age))best=t;
  }
  if(!best)return false;
  wdrop(best);return true;
}
static unsigned wadmit(unsigned floor){
  if(wgpu.failed||!wgpu.started)return nvl_drv_room();
  return tmxTrimTo(floor,WT,wroom,wdropOldestIdle,NULL).room;
}
#define WMAYBE_PIN(t) ((void)0)
#define WENQUEUED(t) ((t)->selected=true)
#else
static unsigned wadmit(unsigned floor){(void)floor;return nvl_drv_room();}
#define WMAYBE_PIN(t) ((t)->selected=true)
#define WENQUEUED(t) ((void)0)
#endif
static WTex *wold(void){
  WTex *r=NULL;
  for(unsigned i=0;i<WT;i++)if(!wgpu.tex[i].selected&&(!r||wgpu.tex[i].age<r->age))r=wgpu.tex+i;
  return r;
}
static WTex *wsheet(const C3D_Tex*t){
  for(unsigned i=0;i<WT;i++){
    WTex *p=wgpu.tex+i;
    if(p->ptr==t->data&&p->shape.width==t->width&&p->shape.height==t->height&&p->shape.fmt==t->fmt&&p->shape.size==t->size){
       p->age=++wgpu.age;WMAYBE_PIN(p);return p->bad?NULL:p;
    }
  }
  const unsigned n=(unsigned)t->width*t->height,need=(n+4095u)&~4095u;
  WTex *p=wold(); if(!p)return NULL;
  wdrop(p);p->ptr=t->data;p->backing=tmnxDescribeTexBacking(t->data,t->size);p->shape=*t;p->id=++wgpu.seq;p->age=++wgpu.age;WMAYBE_PIN(p);
  const uint64_t begin=svcGetSystemTick();
  while(need>WCAP-wgpu.bytes){
    WTex*b=wold();if(!b||!b->nv){
      b=NULL;
      for(unsigned i=0;i<WT;i++)if(wgpu.tex[i].nv&&!wgpu.tex[i].selected&&(!b||wgpu.tex[i].age<b->age))b=wgpu.tex+i;
      if(!b){wdrop(p);return NULL;}
    }wdrop(b);
  }
#ifdef TMNX_GPU_ADMISSION_TRIM
  if(wadmit(WKEEP+need)<WKEEP+need){wdrop(p);return NULL;}
#endif
  p->nv=nvl_drv_memory(n,WKEEP);
  if(!p->nv){wdrop(p);return NULL;}
  bool trueColor=t->fmt==GPU_RGBA4||t->fmt==GPU_RGBA5551;
  unsigned direct[256]={0},used[8]={0};
  td_use(t);const TmTd *pck=td_current;
  if(!trueColor){
    if(!tx_upload(p->nv,t->data,pck,t->width,t->height,t->fmt==GPU_L4,used,tmnxAudioServiceDuringDraw)){
      nvl_drv_free(p->nv);p->nv=NULL;p->bad=true;return NULL;
    }
  }else{
  unsigned xs[1024],ys[1024],so[1024];
  for(unsigned x=0;x<t->width;x++){xs[x]=waxis(x,t->width,t->height,false);so[x]=tiledX(x);}
  for(unsigned y=0;y<t->height;y++)ys[y]=waxis(y,t->width,t->height,true);
  for(unsigned y=0;y<t->height;y++){
    unsigned r=tiledY(y,t->width);
    for(unsigned x=0;x<t->width;x++){
      unsigned at=r+so[x],q;
      {
         uint32_t c=textureColor(t->data,t->fmt,at,NULL);
         q=0;while(q<p->count&&direct[q]!=c)q++;
         if(q==p->count){
           if(q==256||((c>>24)!=0&&(c>>24)!=255)){nvl_drv_free(p->nv);p->nv=NULL;p->bad=true;return NULL;}
           direct[p->count++]=c;
         }
      }
      p->nv[xs[x]|ys[y]]=(uint8_t)q;used[q>>5]|=1u<<(q&31);
    }
    if(!(y&31u))tmnxAudioServiceDuringDraw();
  }
  }
  nvl_drv_before(NULL);
  p->bytes=need;wgpu.bytes+=need;wgpu.total.upload_bytes+=n;
  memcpy(p->used,used,sizeof used);if(trueColor)memcpy(p->colors,direct,sizeof direct);
  wgpu.total.uploads+=svcGetSystemTick()-begin;
  if(wgpu.bytes>wgpu.total.resident_high)wgpu.total.resident_high=wgpu.bytes;
  return p;
}
static bool wfit(unsigned n,const unsigned *index,unsigned dim,float step,float *a,float *b){
  /* Constrain every
     lookup (a raw API coordinate is not necessarily texel-equivalent). */
  double low=-32768.,high=32768.,m=1./64.;
  for(unsigned i=0;i<n;i++){
    const double x=((double)i+0.5)*step;
    if(index[i]&&index[i]+m-x>low)low=index[i]+m-x;
    if(index[i]+1<dim&&index[i]+1.-m-x<high)high=index[i]+1.-m-x;
  }
  if(low>high)return false;
  *a=(float)((low+high)*0.5/dim);
  *b=(float)(((low+high)*0.5+n*step)/dim);
  return isfinite(*a)&&isfinite(*b)&&fabsf(*a)<64&&fabsf(*b)<64;
}
static unsigned wcmp(int v){return v==GPU_GREATER?NV2_CMP_GT:v==GPU_GEQUAL?NV2_CMP_GE:NV2_CMP_ALWAYS;}
static bool wcok(int v){return v==GPU_GREATER||v==GPU_GEQUAL||v==GPU_ALWAYS;}
static unsigned wmaterial(const WTex*t,const uint32_t*pal,uint32_t color,unsigned weight){
  /* Sparse actual-used entries. Equality verifies any hash collision and
     the relevant combiner state. Resident texture generation keys the
     used-index range. No memoization by stage/actor/frame number. */
  uint32_t key=t->id*0x9e3779b1u^color^weight*0x27d4eb2du^(unsigned)s.tint, input[256]={0};
  for(unsigned k=0;k<8;k++)for(uint32_t a=t->used[k];a;a&=a-1){
    unsigned i=k*32u+(unsigned)__builtin_ctz(a);input[i]=pal[i];key=(key^pal[i])*0x01000193u;
  }
  const unsigned set=tmxPalSet(key);
  _Static_assert(MW==256,"two-way 128-set material memo");
  C3D_TexEnv env[3]={s.env[2],s.env[4],s.env[5]};
  for(unsigned j=0;j<2;j++){
    const WMaterial *v=&wmat[set+j];
    if(v->valid&&v->hash==key&&v->texid==t->id&&v->color==color&&v->weight==weight&&v->tint==s.tint&&
       !memcmp(v->env,env,sizeof(env))&&!memcmp(v->input,input,sizeof(input)))return set+j;
  }
  const bool valid[2]={wmat[set].valid,wmat[set+1u].valid};
  const unsigned n=tmxPalVictim(set,key,valid,wslot);WMaterial *m=wmat+n;
  /* Only logical association is retired. No previous in-flight wpal
     bytes are modified, even on an adversarial hash conflict. */
  wslot[n]=0;
  memset(m,0,sizeof *m);
  m->valid=true;m->hash=key;m->texid=t->id;m->color=color;m->weight=weight;m->tint=s.tint;
  {
    memcpy(m->env,env,sizeof env);memcpy(m->input,input,sizeof input);
    for(unsigned k=0;k<8;k++)for(uint32_t a=t->used[k];a;a&=a-1){
      unsigned i=k*32u+(unsigned)__builtin_ctz(a);
      m->output[i]=wargb(shade(input[i],color,(int)weight));
      unsigned alpha=m->output[i]>>24;if(alpha&&alpha!=255u)wfPut(&m->partial,i);
    }
  }
  return n;
}
static bool wcoords(const Draw*d,const C3D_Tex*t,int l,int h,int y,int f,Nv2Draw*out,WCrop *crop){
  const bool swap=d->uv.top<d->uv.bottom;
  const WGeomKey key={
    {d->left,d->top,d->w,d->h,d->cx,d->cy,d->uv.top,d->uv.bottom,d->uv.left,d->uv.right},
    {l,h,y,f},((unsigned)t->width<<16)|t->height,(d->flipX?1u:0u)|(d->flipY?2u:0u)
  };
  unsigned hash=0x811c9dc5u;const unsigned char*k=(const void*)&key;
  for(unsigned i=0;i<sizeof key;i++)hash=(hash^k[i])*16777619u;
  WGeom*g=wgeom+(hash&255u);
  if(g->valid&&!memcmp(&key,&g->key,sizeof key)){
    out->u0=g->u0;out->v0=g->v0;out->u1=g->u1;out->v1=g->v1;*crop=g->crop;return true;
  }
  float ax=0,bx=0,ay=0,by=0,sx,sy;
  if(!swap){ax=(d->uv.right-d->uv.left)*t->width;by=(d->uv.top-d->uv.bottom)*t->height;sx=d->uv.left*t->width;sy=(1-d->uv.top)*t->height;}
  else{bx=(d->uv.bottom-d->uv.top)*t->width;ay=(d->uv.left-d->uv.right)*t->height;sx=d->uv.top*t->width;sy=(1-d->uv.left)*t->height;}
  if(d->flipX){sx+=ax;sy+=ay;ax=-ax;ay=-ay;}
  if(d->flipY){sx+=bx;sy+=by;bx=-bx;by=-by;}
  if(!isfinite(sx)||!isfinite(sy)||!isfinite(ax)||!isfinite(ay)||!isfinite(bx)||!isfinite(by)||
     fabsf(sx)>2048||fabsf(sy)>2048||fabsf(ax)>2048||fabsf(ay)>2048||fabsf(bx)>2048||fabsf(by)>2048||
     d->w<0.5f||d->h<0.5f||fabsf(d->left)>32768||fabsf(d->top)>32768||fabsf(d->cx)>4096||fabsf(d->cy)>4096)return false;
  unsigned xmap[400],ymap[240];
  int fs=fixed(ax/d->w),ft=fixed(sx+((float)l+0.5f-d->left)*ax/d->w);
  int64_t end=(int64_t)ft+(h-l)*(int64_t)fs;
  if(end>INT32_MAX||end<INT32_MIN)return false;
  for(int x=l;x<h;x++,ft+=fs){
     float dx=(float)x+0.5f-(d->left+d->cx);
     xmap[x-l]=swap?clampIndex(fixed(sy+ay*((dx+d->cx)/d->w))>>16,t->height):clampIndex(ft>>16,t->width);
  }
  for(int x=y;x<f;x++){
     float dy=(float)x+0.5f-(d->top+d->cy);
     float r=sy+((float)x+0.5f-d->top)*by/d->h;
     if(fabsf(r)>65536)return false;
     ymap[x-y]=swap?clampIndex(fixed(sx+bx*((dy+d->cy)/d->h))>>16,t->width):
            clampIndex((int)floorf(r),t->height);
  }
  if(!wfit(h-l,xmap,swap?t->height:t->width,swap?ay/d->w:fs/65536.f,&out->u0,&out->u1)||
     !wfit(f-y,ymap,swap?t->width:t->height,swap?bx/d->h:by/d->h,&out->v0,&out->v1))return false;
  *crop=swap?wfBounds(ymap,f-y,xmap,h-l,t->width,t->height):
             wfBounds(xmap,h-l,ymap,f-y,t->width,t->height);
  *g=(WGeom){key,out->u0,out->v0,out->u1,out->v1,*crop,true};
  return true;
}
static bool wfracCrop(const WTex *g,const C3D_Tex *t,WCrop q,const WFrac *mid){
  uint32_t hash=g->id*0x9e3779b1u+q.x0+q.x1*19u+q.y0*31u+q.y1*127u;
  for(unsigned i=0;i<8;i++)hash=(hash^mid->mid[i])*16777619u;
  WCachedFraction *slot=&wfracCache[hash&63u];
  if(slot->valid&&slot->texture==g->id&&slot->region.x0==q.x0&&slot->region.x1==q.x1&&
     slot->region.y0==q.y0&&slot->region.y1==q.y1&&!memcmp(&slot->surviving,mid,sizeof(*mid)))
    return slot->safe;
  unsigned area=(q.x1-q.x0+1u)*(q.y1-q.y0+1u);
  if(area>8192u||area>wscanCredit)return false; /* unknown; old complete CPU fallback */
  wscanCredit-=area;
  /* Read coherent immutable CPU-source tiles only, never live WC/GPU storage.
     The original bytes are already pinned by WDraw and its lifetime guard. */
  td_use(t);
  const TmTd *packed=td_current;bool safe=true;
  const bool direct=g->count!=0;
  for(unsigned y=q.y0;safe&&y<=q.y1;y++){
    const unsigned row=tiledY(y,t->width);
    for(unsigned x=q.x0;x<=q.x1;x++){
      unsigned at=row+tiledX(x);
      if(direct){
        if(wfContainsValue(mid,g->colors,textureColor(t->data,t->fmt,at,NULL))){safe=false;break;}
      }else{
        unsigned k=t->fmt==GPU_L4?at>>1:at;
        unsigned ix=packed?td_byte(packed,k):((const uint8_t*)t->data)[k];
        if(t->fmt==GPU_L4)ix=(ix>>((at&1u)*4))&15u;
        if(wfHas(mid,ix)){safe=false;break;}
      }
    }
  }
  *slot=(WCachedFraction){g->id,q,*mid,true,safe};
  return safe;
}
static unsigned wdraw(const WDraw*j){
  const Draw*d=&j->draw;const C3D_Tex*t=d->texture?&j->descriptor:NULL;
  if(!isfinite(d->w)||!isfinite(d->h)||!isfinite(d->left)||!isfinite(d->top)||
     !isfinite(d->cx)||!isfinite(d->cy)||!isfinite(d->angle)||!isfinite(d->z))return 3;
  if(d->w<=0||d->h<=0)return 0;
  float a,b,c,e;bounds(d,d->angle?cosf(d->angle):1,d->angle?sinf(d->angle):0,&a,&b,&c,&e);
  if(!isfinite(a)||!isfinite(b)||!isfinite(c)||!isfinite(e))return 3;
  int l=clipFrom(a,400),h=clipFrom(c,400),y=clipFrom(b,240),f=clipFrom(e,240);
  if(l>=h||y>=f)return 0;
  s=wgpu.state[j->state];
  bool col=(s.zMask&GPU_WRITE_COLOR)!=0, depth=(s.zMask&GPU_WRITE_DEPTH)!=0;
  unsigned z=depthValue(d->z);
  if(!col&&!depth)return 0;
  if((s.depth&&!wcok(s.zFunc))||(s.alpha&&(!wcok(s.aFunc)||s.aRef<0||s.aRef>255)))return 4;
  if(!t&&!d->angle&&wseedable&&l==0&&h==400&&y==0&&f==240&&col&&depth&&
     !s.alpha&&stateDefault()&&allSolid(&d->tint)&&d->color>>24==255&&
     (!s.depth||s.zFunc==GPU_ALWAYS||(s.zFunc==GPU_GEQUAL?z>=wseed.canonicalD24:z>wseed.canonicalD24))){
       wseed=(NvlSeed){wargb(d->color),z};return 0;
  }
  wseedable=false;
  if(d->angle||!allSolid(&d->tint))return 5;
  bool pre=s.srcRgb==GPU_ONE&&s.srcA==GPU_ONE&&s.dstRgb==GPU_ONE_MINUS_SRC_ALPHA&&s.dstA==GPU_ONE_MINUS_SRC_ALPHA;
  if(col&&!pre&&!stateDefault())return 4;
  if(!t){
    const unsigned a=d->color>>24;
    if(s.alpha&&!testValue(a,(unsigned)s.aRef,s.aFunc))return 0;
#ifndef TMNX_GPU_QA_PARTIAL
    if(col&&a&&a!=255)return 8;
#endif
    if(!depth&&!a&&!pre)return 0;
    if(!wsolid){
      uint64_t stamp=svcGetSystemTick();
#ifdef TMNX_GPU_ADMISSION_TRIM
      if(wadmit(WKEEP+4096u)<WKEEP+4096u)return 6;
#endif
      wsolid=nvl_drv_memory(64,WKEEP);if(!wsolid)return 6;
      memset(wsolid,0,64);nvl_drv_before(NULL);
      wgpu.total.upload_bytes+=64;wgpu.total.uploads+=svcGetSystemTick()-stamp;
    }
    unsigned p=0;const uint32_t color=wargb(d->color);
    /* Only index 0 can be sampled for this immutable single-index sheet.
       All returned palettes are retained through this frame's fence. */
    while(p<wp&&wpal[p][0]!=color)++p;
    if(p==wp){
      if(wp==NVL_PALETTES)return 12;
      memset(wpal[wp],0,sizeof wpal[0]);wpal[wp++][0]=color;
    }
    if(wn==NVL_VERTEX_COMMANDS)return 13;
    Nv2Draw draw={.pal=p,.mask=(col?NV2_MASK_C:0)|(depth?NV2_MASK_Z:0)|(pre?8u:0),
      .zFunc=s.depth?wcmp(s.zFunc):0,.z24=z,.x0=(float)l,.y0=(float)y,.x1=(float)h,.y1=(float)f,
      .u0=.0625f,.v0=.0625f,.u1=.0625f,.v1=.0625f};
    wq[wn++]=(NvlQueued){draw,8,8,NV2_P8,wsolid};return 0;
  }
  if(!wshape(t)||t->filter!=GPU_NEAREST)return 5;
  /* These outcomes need only material/format state. Refuse them before
     touching limited VRAM or performing a promotion that cannot be used. */
  if(t->fmt==GPU_A8&&(col||d->tint.corners[0].color>>24!=255||d->tint.corners[0].blend!=0||
     s.env[4].rgbFunc||s.env[5].rgbFunc||s.env[4].alphaFunc||s.env[5].alphaFunc))return 4;
  if((t->fmt==GPU_L4||t->fmt==GPU_L8)&&!j->pal)return 5;
  WTex*g=wsheet(t);if(!g)return 6;
  bool aref=s.alpha;unsigned af=aref?wcmp(s.aFunc):NV2_CMP_ALWAYS, ar=aref?(unsigned)s.aRef:0;
  unsigned vp=0,ms=UINT32_MAX;const WFrac *part=NULL;WFrac survives={0};
  unsigned fmt=t->fmt==GPU_A8?NV2_A8:NV2_P8;
  if(fmt==NV2_A8){
     if(col || d->tint.corners[0].color>>24!=255 || d->tint.corners[0].blend!=0||
       s.env[4].rgbFunc||s.env[5].rgbFunc||s.env[4].alphaFunc||s.env[5].alphaFunc)return 4;
  }else{
    const uint32_t*pal=g->count?g->colors:j->pal?wgpu.pal[j->pal-1]:NULL;

    float w=d->tint.corners[0].blend;
    if(!pal||!isfinite(w)||w<0||w>1)return 5;
    ms=wmaterial(g,pal,d->tint.corners[0].color,(unsigned)(w*255.f+0.5f));
    part=&wmat[ms].partial;
    /* Native Foot partial alpha is a controlled A/B only. The menu's
       fractional rounding did not pass parity and is not repaired here.
       Normal mode refuses every partial color blend until native parity. */
#ifndef TMNX_GPU_QA_PARTIAL
    if(col&&wfAny(part)){
      unsigned alphaOp=!aref||af==NV2_CMP_ALWAYS?0u:af==NV2_CMP_GE?1u:2u;
      survives=wfFilter(wmat[ms].output,part,alphaOp,ar);
    }
#endif
  }
  Nv2Draw draw={.pal=vp,.mask=(col?NV2_MASK_C:0)|(depth?NV2_MASK_Z:0)|(d->uv.top<d->uv.bottom?NV2_SWAP_UV:0)|(pre?8u:0),
     .aFunc=af,.aRef=ar,.zFunc=s.depth?wcmp(s.zFunc):0,.z24=z,
     .x0=(float)l,.y0=(float)y,.x1=(float)h,.y1=(float)f};
  WCrop sampled;
  if(!wcoords(d,t,l,h,y,f,&draw,&sampled))return 9;
#ifndef TMNX_GPU_QA_PARTIAL
  if(wfAny(&survives)){
    if(!wfracCrop(g,t,sampled,&survives))return 8;
  }
#endif
  if(wn==NVL_VERTEX_COMMANDS)return 13;
  if(ms!=UINT32_MAX){
    vp=tmxPalEmit(wslot+ms,wpal,&wp,NVL_PALETTES,wmat[ms].output);
    if(vp==TMNX_PAL_NONE)return 12;
    draw.pal=vp;
  }
  wq[wn++]=(NvlQueued){draw,t->width,t->height,(uint8_t)fmt,g->nv};
  WENQUEUED(g);
  return 0;
}
typedef struct {int x0,x1,y0,y1;} WPatchBox;
static WPatchBox wpatchBox(const WDraw*j){
  const Draw *d=&j->draw;
  if(!(d->w>0)||!(d->h>0)||!isfinite(d->left)||!isfinite(d->top)||!isfinite(d->angle))return (WPatchBox){0};
  float a,b,c,e;bounds(d,d->angle?cosf(d->angle):1,d->angle?sinf(d->angle):0,&a,&b,&c,&e);
  if(!isfinite(a)||!isfinite(b)||!isfinite(c)||!isfinite(e))return (WPatchBox){0};
  return (WPatchBox){clipFrom(a,400),clipFrom(c,400),clipFrom(b,240),clipFrom(e,240)};
}
/* Cheap monotone upper bound for obviously oversized unsupported regions.
    Do not promote unrelated textures on a frame this implementation cannot
    ever present (e.g. a full-screen ETC or graded unsupported draw). */
 static unsigned wpreflight(void){
   TmnPatchTiles set={0};
   for(unsigned i=0;i<wgpu.nc;i++){
     const WDraw *j=&wgpu.cmd[i];const Draw*d=&j->draw;
     if(!isfinite(d->w)||!isfinite(d->h)||!isfinite(d->left)||!isfinite(d->top)||
        !isfinite(d->cx)||!isfinite(d->cy)||!isfinite(d->angle)||!isfinite(d->z))return 3;
     if(d->w<=0||d->h<=0)continue;
     if(!d->angle&&allSolid(&d->tint)&&(!d->texture||
        (wshape(&j->descriptor)&&j->descriptor.filter==GPU_NEAREST)))continue;
     WPatchBox k=wpatchBox(j);
     if(k.x0>=k.x1||k.y0>=k.y1)continue;
     if(!tmxPatchMark(&set,(TmnPatchRect){k.x0,k.y0,k.x1,k.y1}))return 3;
   }
   unsigned sum=0;
   for(unsigned i=0;i<TMNX_PATCH_TILE_Y;i++)sum+=(unsigned)__builtin_popcountll(set.row[i]);
   return sum*(TMNX_PATCH_TILE*TMNX_PATCH_TILE)>TMNX_PATCH_MAX_PIXELS?5u:0u;
 }
 typedef struct {unsigned pixels,rects,depth;} PendingPatch;
 static bool wtryExactPatch(const uint8_t *why,unsigned commands,PendingPatch *pending){
   ++patchCounters.attempts;
  TmnPatchRect q={400,240,0,0};unsigned bad=0;TmnPatchTiles dirty={0};
  if(!top||!top->depth||!top->frameBuf.colorBuf||wn>=NVL_VERTEX_COMMANDS-1)return false;
  for(unsigned i=0;i<commands;i++){
    if(!why[i])continue;
    if(why[i]!=4&&why[i]!=5&&why[i]!=8&&why[i]!=9)return false;
    const WPatchBox d=wpatchBox(&wgpu.cmd[i]);
    if(d.x0>=d.x1||d.y0>=d.y1)return false;
    if(!tmxPatchMark(&dirty,(TmnPatchRect){(uint16_t)d.x0,(uint16_t)d.y0,(uint16_t)d.x1,(uint16_t)d.y1}))return false;
    if(d.x0<q.l)q.l=(uint16_t)d.x0;if(d.x1>q.r)q.r=(uint16_t)d.x1;
    if(d.y0<q.t)q.t=(uint16_t)d.y0;if(d.y1>q.b)q.b=(uint16_t)d.y1;
    ++bad;
  }
  if(!bad||!tmxPatchBox(q))return false;
  const unsigned area=(q.r-q.l)*(q.b-q.t);
  TmnPatchTilePlan t={0};
  if(!tmxPatchTilePlan(&dirty,&t))return false;
  if(area<=TMNX_PATCH_MAX_PIXELS&&area*4u<=t.pixels*5u&&tmxPatchPitch(q)*(q.b-q.t)<=TMNX_PATCH_MAX_BYTES)
    t=(TmnPatchTilePlan){.n=1,.pixels=area,.bytes=tmxPatchPitch(q)*(q.b-q.t),.q={q}};
  if(t.n+wn>=NVL_VERTEX_COMMANDS)return false;
  unsigned floor=WKEEP+(!hiddenPatch?TMNX_PATCH_MAX_BYTES:0);
  if(wadmit(floor)<floor)return false;
  const uint64_t stamp=svcGetSystemTick();
  uint32_t *c=top->frameBuf.colorBuf,*z=(uint32_t*)top->depth;
  const State saved=s;
  uint32_t p0[256];memcpy(p0,palette,sizeof(p0));
  const uint8_t *pbegin=palKey;C3D_RenderTarget *tbegin=target;
  for(unsigned rect=0;rect<t.n;rect++){
    q=t.q[rect];
    for(unsigned y=q.t;y<q.b;y++)for(unsigned x=q.l;x<q.r;x++){
      const unsigned at=y*400u+x;c[at]=wgpu.clear;z[at]=0;
    }
    unsigned prevS=UINT32_MAX,prevP=UINT32_MAX;
    target=top;boundInvalidate(top);paintPatch=&q;
    for(unsigned i=0;i<commands;i++){
    const WDraw *j=&wgpu.cmd[i];Draw d=j->draw;d.texture=d.texture?(C3D_Tex*)&j->descriptor:NULL;
    if(j->state!=prevS){prevS=j->state;s=wgpu.state[prevS];}
    if(j->pal!=prevP){
      prevP=j->pal;palKey=prevP?(const uint8_t*)wgpu.pal[prevP-1]:NULL;
      if(palKey)memcpy(palette,palKey,sizeof(palette));
    }
      paint(&d);
    }
  }
  paintPatch=NULL;boundInvalidate(top);target=tbegin;s=saved;palKey=pbegin;memcpy(palette,p0,sizeof(p0));
  TmnPatchPlan plans[TMNX_PATCH_TILE_MAX];
  unsigned used=t.n+wn, count=0;
  for(unsigned rect=0;rect<t.n;rect++){
    if(used>=NVL_VERTEX_COMMANDS||count>=TMNX_PATCH_MAX_DEPTH){
      patchCounters.paint_plan_ticks+=svcGetSystemTick()-stamp;return false;
    }
    unsigned extra=NVL_VERTEX_COMMANDS-used, limit=TMNX_PATCH_MAX_DEPTH-count;
    if(!tmxPlanPatch(plans+rect,t.q[rect],z,limit<extra?limit:extra)){
      patchCounters.paint_plan_ticks+=svcGetSystemTick()-stamp;return false;
    }
    count+=plans[rect].nd;used+=plans[rect].nd;
  }
  patchCounters.paint_plan_ticks+=svcGetSystemTick()-stamp;
  const uint64_t start=svcGetSystemTick();
  if(!hiddenPatch){
    hiddenPatch=nvl_drv_memory(TMNX_PATCH_MAX_BYTES,WKEEP);
    if(!hiddenPatch){
      const uint64_t cost=svcGetSystemTick()-start;patchCounters.copy_ticks+=cost;wgpu.total.uploads+=cost;return false;
    }
  }

  unsigned offset=0;
  for(unsigned rect=0;rect<t.n;rect++){
    TmnPatchPlan *p=&plans[rect];
    if((offset&63u)||offset>=TMNX_PATCH_MAX_BYTES||
       !tmxPackPatchColor(hiddenPatch+offset/4u,TMNX_PATCH_MAX_BYTES-offset,c,p)){
       nvl_drv_before(NULL);
       const uint64_t cost=svcGetSystemTick()-start;patchCounters.copy_ticks+=cost;
       wgpu.total.uploads+=cost;wgpu.total.upload_bytes+=offset;patchCounters.copy_bytes+=offset;return false;
    }
    offset+=p->bytes;
  }
  nvl_drv_before(NULL);
  const uint64_t cost=svcGetSystemTick()-start;patchCounters.copy_ticks+=cost;patchCounters.copy_bytes+=offset;
  wgpu.total.uploads+=cost;wgpu.total.upload_bytes+=offset;
  /* Depth-only quads overwrite every patch D24 fragment exactly once.
     They disable the comparison/write color and use opaque-source-independent alpha ALWAYS.
     Hardware format knowledge is isolated to the one full linear ARGB copy afterward. */
  offset=0;
  for(unsigned rect=0;rect<t.n;rect++){
   const TmnPatchPlan p=plans[rect];q=p.box;
   for(unsigned i=0;i<p.nd;i++){
    const TmnPatchDepth *d=&p.depth[i];
    Nv2Draw t={.mask=NV2_MASK_Z,.aFunc=NV2_CMP_ALWAYS,.zFunc=NV2_CMP_ALWAYS,.z24=d->z,
      .x0=d->box.l,.y0=d->box.t,.x1=d->box.r,.y1=d->box.b,
      .u0=.0625f,.v0=.0625f,.u1=.0625f,.v1=.0625f};
    wq[wn++]=(NvlQueued){t,8,8,NV2_A8,hiddenPatch};
  }
  Nv2Draw ar={.mask=NV2_MASK_C,.aFunc=NV2_CMP_ALWAYS,.zFunc=NV2_CMP_ALWAYS,
    .x0=q.l,.y0=q.t,.x1=q.r,.y1=q.b,.u1=(float)(q.r-q.l),.v1=(float)(q.b-q.t)};
   wq[wn++]=(NvlQueued){ar,(uint16_t)(q.r-q.l),(uint16_t)(q.b-q.t),NVL_PATCH_ARGB,hiddenPatch+offset/4u};
   offset+=p.bytes;
  }
  *pending=(PendingPatch){t.pixels,t.n,count};return true;
}
static void wend(void){
  if(!wgpu.collecting)return;
  const uint64_t begin=svcGetSystemTick(),ub=wgpu.total.uploads;
  unsigned why=wpreflight();State saved=s;PendingPatch pending={0};
  if(!why&&!wgpu.started){
    uint32_t *a,*b;unsigned ignored;
    if(!nvl_drv_start(&a,&b,&ignored)){wgpu.failed=true;why=10;}else wgpu.started=true;
  }
  wseed=(NvlSeed){wargb(wgpu.clear),0}; wseedable=true;
  wn=wp=0;wscanCredit=32768u;memset(wslot,0,sizeof wslot);
  for(unsigned i=0;i<WT;i++)wgpu.tex[i].selected=false;
  if(!why){
    uint8_t rem[WMAX]={0};bool spatial=true;
    for(unsigned i=0;i<wgpu.nc;i++){
      const unsigned reason=wdraw(wgpu.cmd+i);
      rem[i]=(uint8_t)reason;
      if(reason&&!why)why=reason;
      if(reason&&reason!=4&&reason!=5&&reason!=8&&reason!=9){why=reason;spatial=false;break;}
    }
    if(why&&spatial&&wn&&wtryExactPatch(rem,wgpu.nc,&pending))why=0;
  }
  s=saved;
  unsigned free=why?nvl_drv_room():wadmit(WKEEP);if(!wgpu.total.min_phys_free||free<wgpu.total.min_phys_free)wgpu.total.min_phys_free=free;
  if(!why&&free<WKEEP)why=6;
  /* Cached rectangle paint and planning are fully inside prep. Texture
     transport is charged separately but also inside end-to-end frame time. */
  wgpu.total.prepares+=svcGetSystemTick()-begin-(wgpu.total.uploads-ub);
  if(!why){
     uint32_t page=0;uint64_t built=0,now=svcGetSystemTick();
     if(!nvl_whole_run(wq,wn,wpal,wp,&wseed,&page,&built)){
        wgpu.failed=true;why=11;
     }
     wgpu.total.compose_ticks+=built;wgpu.total.submit_ticks+=svcGetSystemTick()-now;
     if(!why){
       now=svcGetSystemTick();
       if(tmnxWholeFlip(page)){
         wgpu.total.flip_ticks+=svcGetSystemTick()-now;
         if(pending.rects){
           ++patchCounters.committed;patchCounters.committed_pixels+=pending.pixels;
           patchCounters.committed_rects+=pending.rects;patchCounters.committed_depth_quads+=pending.depth;
         }
         wgpu.total.gpu++;wgpu.total.draws+=wn;
         wgpu.dirtyGPU=true;wgpu.collecting=false;wgpu.nc=wgpu.ns=wgpu.np=0;topDirty=false;
         return;
       }
       wgpu.failed=true;why=11;
     }
  }
  wgpu.rejected=why;
  wreplay();
}
static void wqa(void){
  ++wgpu.total.frames;
  if(topDirty){
    ++wgpu.total.cached;
    if(wgpu.rejected){
      ++wgpu.total.rejected;
      tmxRecordFallbackReason(wgpu.total.reason,wgpu.rejected);
    }
  }
  wgpu.rejected=0;
}
void tmnxWholeTelemetry(TwgCounters*out){if(out)*out=wgpu.total;}
