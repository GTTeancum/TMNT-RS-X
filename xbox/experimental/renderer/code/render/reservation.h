/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMX_RESERVATION_H
#define TMX_RESERVATION_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
enum { TXP_PAGE=4096, TXP_MAX=128 };
typedef struct {
  unsigned payload;    /* byte-exact full mirror; zero for empty entry */
  bool selected;       /* referenced by the finalized ordinary draw queue */
  bool resident;       /* existing valid GPU mirror (same source generation) */
} TxMirror;
typedef struct {
  unsigned selected,need,reclaimable,missing,auxBytes,extraFree,extraCap;
} TxNeed;
static inline unsigned txpPages(unsigned b){return (b+(TXP_PAGE-1u))&~(TXP_PAGE-1u);}
/* No eviction or GPU write. Entries are uniquely identified by validated
   descriptor plus source generation, not sprite command; aux sources
   (solid and patch scratch) are accounted separately from mirror cap. */
static inline bool txpCheck(const TxMirror *m,unsigned n,unsigned room,
                            unsigned floor,unsigned cap,
                            unsigned aux,TxNeed*out)
{
 if(!m||!out||!room||n>TXP_MAX||!floor||floor>64u*1024u*1024u||
    cap>16u*1024u*1024u||aux>2u*1024u*1024u)return false;
 TxNeed q={0}; q.auxBytes=txpPages(aux); unsigned idle=0;
 for(unsigned i=0;i<n;i++){
   if(m[i].payload>1024u*1024u||(!m[i].payload&&(m[i].resident||m[i].selected)))return false;
   const unsigned bytes=txpPages(m[i].payload);
   if(m[i].selected){
     q.selected+=bytes;
     if(!m[i].resident){q.need+=bytes;++q.missing;}
   }else if(m[i].resident)idle+=bytes;
 }
 q.reclaimable=idle;
 if(q.selected>cap)return false;
 const unsigned capRoom=cap-q.selected;
 q.extraCap=idle>capRoom?idle-capRoom:0;
 const unsigned target=floor+q.need+q.auxBytes;
 q.extraFree=target>room?target-room:0;
 *out=q;
 return q.extraFree<=idle;
}
typedef struct {
  void *(*reserve)(unsigned payload,void*);
  void (*release)(void*,void*);
  unsigned (*room)(void*);
} TxReserve;
/* Reserve the complete batch before any NV2A texel write. Re-read actual
   physical floor after each allocation, and tear down every incomplete
   batch. Keep descriptors/IDs unchanged and never release old residents
   here. Caller commits/revalidates the journal before subsequent uploads. */
static inline bool txpReserve(const unsigned *requests,unsigned n,
                       unsigned floor,void **out,const TxReserve *op,void *ctx)
{
 if(!requests||!out||!op||!op->reserve||!op->release||!op->room||!floor||
    n>TXP_MAX+2u)return false;
 for(unsigned i=0;i<n;i++){if(out[i]||!requests[i]||requests[i]>2u*1024u*1024u)return false;}
 if(op->room(ctx)<floor)return false;
 unsigned made=0;
 for(;made<n;){
   const unsigned want=requests[made],free=op->room(ctx);
   if(free<floor || free-floor<txpPages(want))break;
   void*p=op->reserve(want,ctx);
   if(!p)break;
   out[made++]=p;
 }
 if(made==n&&op->room(ctx)>=floor)return true;
 while(made){--made;op->release(out[made],ctx);out[made]=NULL;}
 return false;
}
#endif
