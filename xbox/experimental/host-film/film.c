/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host-only out-of-band recording of already submitted app pixels and PCM.
 * No audio operations beyond copying the completed callback data. */
#define _POSIX_C_SOURCE 200809L
#include "film.h"
#include <assert.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/statvfs.h>
#include <unistd.h>

#if defined(TMNX_XBOX)||__BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error This untimed recorder is private little-endian native host only.
#endif
enum { VP=32, AP=256, VFRAME=400*240*4, AFRAME=16384 };
static const uint64_t MAX_VIDEO=UINT64_C(12)*1024*1024*1024;
static const uint64_t MAX_SOUND=UINT64_C(384)*1024*1024;
typedef struct { char type[4]; uint32_t x,y,n; uint64_t at,bytes; } Header;
_Static_assert(sizeof(Header)==32,"private film header");
typedef struct { Header h; unsigned char data[VFRAME]; } Video;
typedef struct { Header h; unsigned char data[AFRAME]; } Audio;
static Video *v;static Audio *a;
static FILE *video,*audio,*event;
static pthread_t writer;
static atomic_uint vr,vw,ar,aw,users,failures;
static atomic_bool active,stop_writer,device_ok;
static bool launched,finished;
static uint64_t vb,ab;

static uint64_t now(void){
 struct timespec t;
 if(clock_gettime(CLOCK_MONOTONIC,&t))abort();
 return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(unsigned)t.tv_nsec;
}
static void fault(void){atomic_fetch_add_explicit(&failures,1,memory_order_relaxed);}
static bool enter(void){
 atomic_fetch_add_explicit(&users,1,memory_order_seq_cst);
 if(atomic_load_explicit(&active,memory_order_seq_cst))return true;
 atomic_fetch_sub_explicit(&users,1,memory_order_seq_cst);
 return false;
}
static void leave(void){atomic_fetch_sub_explicit(&users,1,memory_order_seq_cst);}
static bool store(FILE *f,const Header *h,const void*data,uint64_t*bytes,uint64_t cap){
 if(h->bytes>cap-*bytes)return false;
 bool ok=fwrite(h,1,sizeof *h,f)==sizeof *h&&fwrite(data,1,h->bytes,f)==h->bytes;
 if(ok)*bytes+=h->bytes;
 return ok;
}
static void *sink(void *ignored){
 (void)ignored;
 for(;;){
  unsigned i=atomic_load_explicit(&ar,memory_order_relaxed),j=atomic_load_explicit(&vr,memory_order_relaxed);
  const unsigned ea=atomic_load_explicit(&aw,memory_order_acquire),ev=atomic_load_explicit(&vw,memory_order_acquire);
  while(i!=ea){
   Audio *r=a+(i&(AP-1));if(!store(audio,&r->h,r->data,&ab,MAX_SOUND))fault();
   atomic_store_explicit(&ar,++i,memory_order_release);
  }
  while(j!=ev){
   Video *r=v+(j&(VP-1));if(!store(video,&r->h,r->data,&vb,MAX_VIDEO))fault();
   atomic_store_explicit(&vr,++j,memory_order_release);
  }
  if(atomic_load_explicit(&stop_writer,memory_order_acquire)&&
     i==atomic_load_explicit(&aw,memory_order_acquire)&&j==atomic_load_explicit(&vw,memory_order_acquire))break;
  struct timespec t={0,1000000};nanosleep(&t,NULL);
 }
 return NULL;
}
static void ensureEvent(const char*op){
 if(event){if(fprintf(event,"%s\t%" PRIu64 "\n",op,now())<0)fault();if(fflush(event))fault();}
}
bool tmfilmInit(void){
 if(launched||finished)return false;
 struct statvfs s;
 if(statvfs(".",&s)||(uint64_t)s.f_bavail*s.f_frsize<UINT64_C(5)*1024*1024*1024)return false;
 v=calloc(VP,sizeof *v);a=calloc(AP,sizeof *a);
 video=fopen("film-screen.rgbaq","wbx");audio=fopen("film-sdl.s16q","wbx");event=fopen("film-events.tsv","wx");
 if(!v||!a||!video||!audio||!event)return false;
 setvbuf(video,NULL,_IOFBF,512*1024);setvbuf(audio,NULL,_IOFBF,64*1024);
 if(pthread_create(&writer,NULL,sink,NULL))return false;
 launched=true;
 ensureEvent("open");
 if(atexit(tmfilmStop))return false;
 atomic_store_explicit(&active,true,memory_order_seq_cst);
 fprintf(stderr,"TMFILM|ready|app-sdl-video-and-stereo-callback|one monotonic clock\n");
 return true;
}
void tmfilmStop(void){
 if(!launched||finished)return;
 atomic_store_explicit(&active,false,memory_order_seq_cst);
 while(atomic_load_explicit(&users,memory_order_seq_cst)){
    struct timespec t={0,1000000};nanosleep(&t,NULL);
 }
 atomic_store_explicit(&stop_writer,true,memory_order_release);
 pthread_join(writer,NULL);
 ensureEvent("close");
 if(fclose(video))fault();
 if(fclose(audio))fault();
 if(fclose(event))fault();
 unsigned vtotal=atomic_load(&vw),atotal=atomic_load(&aw),err=atomic_load(&failures);
 bool ok=atomic_load(&device_ok)&&!err&&vtotal&&atotal;
 FILE *f=fopen("film-close.tsv","wx");
 if(f){
    fprintf(f,"TMFILM-CLOSED-1\t%u\t%u\t%u\t%" PRIu64 "\t%" PRIu64 "\t%u\n",
            vtotal,atotal,err,vb,ab,ok);
    if(fclose(f))ok=false;
 }else ok=false;
 fprintf(stderr,"TMFILM|closed|frames=%u|blocks=%u|errors=%u|ok=%u\n",vtotal,atotal,err,ok);
 free(v);free(a);finished=true;
}
void tmfilmVideo(const uint32_t *rgba,unsigned w,unsigned h,unsigned pitch){
 if(!enter())return;
 unsigned j=atomic_load_explicit(&vw,memory_order_relaxed);
 if(!rgba||w!=400||h!=240||pitch<w||pitch>1024||j-atomic_load_explicit(&vr,memory_order_acquire)>=VP){fault();leave();return;}
 Video *dst=v+(j&(VP-1));dst->h=(Header){{'T','M','V','1'},w,h,j,now(),VFRAME};
 for(unsigned y=0;y<h;y++)memcpy(dst->data+(size_t)y*w*4,rgba+(size_t)y*pitch,w*4u);
 atomic_store_explicit(&vw,j+1,memory_order_release);
 leave();
}
void tmfilmAudioFormat(int hz,unsigned channels,unsigned sdl_fmt,unsigned block){
 if(!launched||finished)return;
 bool format=hz==48000&&channels==2&&sdl_fmt==0x8010&&block>=128&&block<=4096;
 atomic_store_explicit(&device_ok,format,memory_order_release);
 if(!format)fault();
 if(fprintf(event,"audio_format\t%" PRIu64 "\t%d\t%u\t%u\t%u\n",now(),hz,channels,sdl_fmt,block)<0||fflush(event))fault();
}
void tmfilmAudio(const void *pcm,size_t bytes){
 if(!enter())return;
 unsigned i=atomic_load_explicit(&aw,memory_order_relaxed);
 if(!pcm||!bytes||(bytes%4)||bytes>AFRAME||i-atomic_load_explicit(&ar,memory_order_acquire)>=AP){fault();leave();return;}
 Audio *dst=a+(i&(AP-1));dst->h=(Header){{'T','M','A','1'},48000,2,i,now(),bytes};
 memcpy(dst->data,pcm,bytes);
 atomic_store_explicit(&aw,i+1,memory_order_release);
 leave();
}
void tmfilmHold(bool hold){if(launched&&!finished)ensureEvent(hold?"hold":"resume");}
void tmfilmContext(unsigned kind,int st,int gate,int wave,unsigned live,unsigned enemies,
                   int hp,unsigned frame,unsigned present){
 if(launched&&!finished){
  if(fprintf(event,"context\t%" PRIu64 "\t%u\t%d\t%d\t%d\t%u\t%u\t%d\t%u\t%u\n",
     now(),kind,st,gate,wave,live,enemies,hp,frame,present)<0||fflush(event))fault();
 }
}
