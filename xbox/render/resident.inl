/* SPDX-License-Identifier: GPL-3.0-or-later
   Own the already-read target sprite transport; no simultaneous old/dense
   sheet. Per-descriptor addresses, not editable scene IDs or sim logic.
   This is part of textures.c after its allocation counters are declared. */
#include <zlib.h>
#define TMNX_TD_VALIDATOR_ONLY 1
#include "sample.h"
#undef TMNX_TD_VALIDATOR_ONLY
typedef struct TdLive {
    TmTd sample;
    void *file;
    size_t fileBytes;
    struct TdLive *next;
#ifdef TMNX_STAGE_COLOR_CACHE
    uint32_t colorCacheLife;
#endif
} TdLive;
#ifdef TMNX_STAGE_COLOR_CACHE
/* No alias to an earlier lifetime, even after allocator/descriptor reuse.
   On theoretical serial exhaustion new adoptions use uncached drawing. */
static uint32_t tdColorCacheSerial;
_Static_assert(offsetof(TdLive,sample)==0,"resident dictionary first");
uint32_t tmnxTdColorCacheLife(const TmTd *resident){
    /* Caller passes only the live result of tmnxTdLookup on this target. */
    return resident?((const TdLive*)resident)->colorCacheLife:0;
}
extern void tmnxRenderForgetStageColor(uint32_t);
#endif
/* Mutated only on the same original load/free thread. The upstream async
   decoder never sees cooked sheets. The CPU presenter drains before free. */
static TdLive *td_index[128];
static unsigned td_active,td_loads,td_errors,td_chained;
static size_t td_logical,td_resident,td_max_saving;
static unsigned td_bucket(const void *p){uintptr_t k=(uintptr_t)p>>4;return (unsigned)((k^(k>>7)^(k>>15))&127u);}
const TmTd *tmnxTdLookup(const void*p) {
  if(!p)return NULL;
  for(TdLive*m=td_index[td_bucket(p)];m;m=m->next)if((const void*)m==p)return &m->sample;
  return NULL;
}
void tmnxTdBudget(unsigned *active,unsigned *loads,unsigned *errors,size_t*logical,size_t*resident,size_t*best){
 if(active)*active=td_active;if(loads)*loads=td_loads;if(errors)*errors=td_errors;
 if(logical)*logical=td_logical;if(resident)*resident=td_resident;if(best)*best=td_max_saving;
}
#if defined(TMNX_TD_REPORT) && defined(TMNX_XBOX)
#include <xboxkrnl/xboxkrnl.h>
#endif
static void td_note(void){
#if defined(TMNX_TD_REPORT) && defined(TMNX_XBOX)
 if(td_loads<=3 || !(td_loads&15)){char b[224];snprintf(b,sizeof(b),"TMNI|td_store|active=%u|loaded=%u|errors=%u|resident=%u|logical=%u|peak_saved=%u",td_active,td_loads,td_errors,(unsigned)td_resident,(unsigned)td_logical,(unsigned)td_max_saving);DbgPrint("%s\n",b);}
#endif
}
#ifdef TMNX_TRANSITION_PROBE
extern void tmnw_read(unsigned,size_t);
#define TDW_SAMPLE(source,amount) tmnw_read(source,amount)
#else
#define TDW_SAMPLE(source,amount) ((void)0)
#endif
#ifdef TMNX_SCX_DEFLATE
static voidpf td_zalloc(voidpf opaque,uInt n,uInt span){
 (void)opaque;if(!n||!span||n>SIZE_MAX/span)return NULL;void*p=calloc(n,span);if(p)TDW_SAMPLE(3,(size_t)n*span);return p;
}
static void td_zfree(voidpf opaque,voidpf p){(void)opaque;free(p);}
#endif
int tmnxTdAdopt(C3D_Tex*t,void*owner,size_t size,uint8_t*highest){
 const uint8_t*p=owner;
#ifdef TMNX_SCX_DEFLATE
 if(p&&size>=4&&p[0]=='S'&&p[1]=='C'&&p[2]=='Z'&&p[3]=='1'){
   if(!t||size<=72||size>1048576||td_rd(p+4)!=64)goto bad;
   unsigned raw=td_rd(p+20),inner=td_rd(p+64),in=(unsigned)size-72;
   if(raw<131072||raw>1048576||inner<36||inner>=raw-64||in>=inner||
      (uint32_t)crc32(0L,p+72,in)!=td_rd(p+68))goto bad;
   uint8_t *q=malloc(64u+inner);if(!q)goto bad;TDW_SAMPLE(2,size+64u+inner);memcpy(q,p,64);q[2]='X';
   z_stream zs={0};zs.zalloc=td_zalloc;zs.zfree=td_zfree;
   zs.next_in=(Bytef*)(p+72);zs.avail_in=in;zs.next_out=q+64;zs.avail_out=inner;
   if(inflateInit(&zs)!=Z_OK){free(q);goto bad;}
   const int zr=inflate(&zs,Z_FINISH);
   bool exact=zr==Z_STREAM_END&&zs.total_in==in&&zs.total_out==inner;
   if(inflateEnd(&zs)!=Z_OK||!exact){free(q);goto bad;}
   /* Inner data becomes immutable ownership only after validation succeeds.
      Never allocate a full dense sheet and never launch an embedded payload. */
   int z=tmnxTdAdopt(t,q,64u+inner,highest);if(z!=1){free(q);return -1;}
   free(owner);return 1;
 }
#endif
 if(!p||size<4||p[0]!='S'||p[1]!='C'||p[2]!='X'||p[3]!='1')return 0;
 if(!t||size<100 || td_rd(p+4)!=64)goto bad;
 const unsigned w=td_rd(p+8),h=td_rd(p+12),fmt=td_rd(p+16),raw=td_rd(p+20),top=td_rd(p+24);
 if(w<8||w>1024||h<8||h>1024||(w&(w-1))||(h&(h-1))||fmt!=GPU_L8||raw!=w*h||raw<131072||top>255||size>=raw)goto bad;
 if((uint32_t)crc32(0L,p+64,(uInt)(size-64))!=td_rd(p+28))goto bad;
 TmTd s;if(!td_open(&s,p+64,size-64,raw))goto bad;
 const unsigned blockBytes=s.cols*(s.mask+1);unsigned maxIndex=0;
 for(unsigned i=0;i<blockBytes && maxIndex<255;++i)if(s.blocks[i]>maxIndex)maxIndex=s.blocks[i];
 if(top!=maxIndex)goto bad;
 TdLive*m=malloc(sizeof(*m));if(!m)goto bad;
 m->sample=s;m->file=owner;m->fileBytes=size;
#ifdef TMNX_STAGE_COLOR_CACHE
 m->colorCacheLife=tdColorCacheSerial<UINT32_MAX?++tdColorCacheSerial:0;
#endif
 const unsigned b=td_bucket(m);m->next=td_index[b];if(m->next)td_chained++;td_index[b]=m;
 *t=(C3D_Tex){.width=w,.height=h,.fmt=GPU_L8,.size=raw,.data=m,.filter=GPU_NEAREST};
 if(highest)*highest=top;
 const size_t used=size+sizeof(*m);td_logical+=raw;td_resident+=used;td_active++;td_loads++;
 if(td_logical-td_resident>td_max_saving)td_max_saving=td_logical-td_resident;
 TDW_SAMPLE(2,used);allocated+=used;if(allocated>texturePeak)texturePeak=allocated;tmnxTextureCacheFlush(owner,size);td_note();return 1;
bad:
 td_errors++;return -1;
}
static bool td_release(void*p){
 if(!p)return false;
 TdLive **pp=td_index+td_bucket(p);
 while(*pp){TdLive*m=*pp;
  if((void*)m==p){*pp=m->next;const size_t n=m->fileBytes+sizeof(*m);td_logical-=m->sample.raw;td_resident-=n;td_active--;allocated-=n;
#ifdef TMNX_STAGE_COLOR_CACHE
   tmnxRenderForgetStageColor(m->colorCacheLife);
#endif
   tmnxTextureCacheFlush(m->file,m->fileBytes);free(m->file);free(m);return true;}
  pp=&m->next;
 }
 return false;
}
