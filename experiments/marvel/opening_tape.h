/* Private exact light-input tape and fixed-width witness digest, no raw images. */
#ifndef MARVEL_OPENING_TAPE_H
#define MARVEL_OPENING_TAPE_H
#include "opening_scene.h"
#include <stdio.h>
#include <string.h>

enum { OPENING_TAPE_LIMIT = 4500, OPENING_TAPE_WIDTH=80 };
typedef struct OpeningTapeFrame {
    uint64_t witness, pixels;
    uint8_t buttons;
} OpeningTapeFrame;
typedef struct OpeningTape {
    uint32_t count;
    OpeningTapeFrame frame[OPENING_TAPE_LIMIT];
} OpeningTape;

#ifndef OPENING_TAPE_READ_ONLY
static bool opening_tape_bits(OpeningInput i,uint8_t *out)
{
    if(!out||i.horizontal<-1||i.horizontal>1||i.vertical<-1||i.vertical>1||
       i.attack_held!=i.attack_pressed) return false;
    *out=(uint8_t)((i.horizontal+1)|((i.vertical+1)<<2)|(i.attack_pressed?16:0));
    return true;
}

#endif

static bool opening_tape_input(uint8_t bits,OpeningInput *out)
{
    if(!out||(bits&0xe0)||(bits&3)==3||((bits>>2)&3)==3) return false;
    bool x=(bits&16)!=0;
    *out=(OpeningInput){(int8_t)((int)(bits&3)-1),(int8_t)((int)((bits>>2)&3)-1),x,x};
    return true;
}

#ifndef OPENING_TAPE_READ_ONLY
static void opening_le_put(uint8_t *b,uint64_t v,unsigned n)
{
    for(unsigned i=0;i<n;++i) b[i]=(uint8_t)(v>>(8*i));
}
#endif

static uint64_t opening_le_get(const uint8_t *b,unsigned n)
{
    uint64_t v=0;
    for(unsigned i=0;i<n;++i) v|=(uint64_t)b[i]<<(8*i);
    return v;
}

static bool opening_tape_read(FILE *f,OpeningTape *t)
{
    if(!t) return false;
    t->count=0;
    uint8_t h[16];
    if(!f||fread(h,1,sizeof h,f)!=sizeof h||memcmp(h,"MOT1",4)||
        opening_le_get(h+4,2)!=1||opening_le_get(h+6,2)!=OPENING_TAPE_WIDTH||
        opening_le_get(h+12,4)!=0) return false;
    uint32_t n=(uint32_t)opening_le_get(h+8,4);
    if(!n||n>OPENING_TAPE_LIMIT) return false;
    bool previous=false;
    for(uint32_t i=0;i<n;++i) {
        uint8_t b[17];OpeningInput in;
        if(fread(b,1,sizeof b,f)!=sizeof b||!opening_tape_input(b[0],&in)||
           (previous&&in.attack_pressed)) return false;
        previous=in.attack_pressed;
        t->frame[i]=(OpeningTapeFrame){opening_le_get(b+1,8),opening_le_get(b+9,8),b[0]};
    }
    if(fgetc(f)!=EOF||ferror(f)) return false;
    t->count=n;
    return true;
}

#ifndef OPENING_TAPE_READ_ONLY
static bool opening_tape_write(FILE *f,const OpeningTape *t)
{
    uint8_t h[16]={'M','O','T','1',1,0,OPENING_TAPE_WIDTH,0};
    if(!f||!t||!t->count||t->count>OPENING_TAPE_LIMIT) return false;
    opening_le_put(h+8,t->count,4);
    if(fwrite(h,1,sizeof h,f)!=sizeof h) return false;
    bool previous=false;
    for(uint32_t i=0;i<t->count;++i) {
        const OpeningTapeFrame *r=&t->frame[i];
        uint8_t b[17]={r->buttons};OpeningInput in;
        if(!opening_tape_input(r->buttons,&in)||(previous&&in.attack_pressed)) return false;
        previous=in.attack_pressed;
        opening_le_put(b+1,r->witness,8);
        opening_le_put(b+9,r->pixels,8);
        if(fwrite(b,1,sizeof b,f)!=sizeof b) return false;
    }
    return fflush(f)==0 && !ferror(f);
}

#endif

static void opening_hash_uint(uint64_t *h,uint32_t x)
{
    for(unsigned j=0;j<4;++j) {
        *h^=(uint8_t)(x>>(8*j));
        *h*=UINT64_C(1099511628211);
    }
}
static void opening_hash_float(uint64_t *h,float x)
{
    uint32_t bits=0;
    memcpy(&bits,&x,sizeof bits);
    opening_hash_uint(h,bits);
}
static void opening_hash_vec(uint64_t *h,OpeningVec3 p)
{
    opening_hash_float(h,p.x);opening_hash_float(h,p.y);opening_hash_float(h,p.z);
}

/* Hash deliberate fields only; never struct padding, endianness, pointer
 * values or wall time. Float bits make same-build regression strict; do
 * not claim compiler/platform or retail physics parity from a match. */
static uint64_t opening_tape_witness(const OpeningWitness *w)
{
    uint64_t h=UINT64_C(14695981039346656037);
    const uint32_t items[]={(uint32_t)w->row,w->tick,w->transitions,w->camera_block_owned,
        w->player_has_control,w->bug_is_blocking,w->bug_grounded,w->landed,w->hit_frozen,
        w->player_hit,w->bug_hit,w->bug_ko,w->camera_released,w->hero_attacking,w->bug_attacking,
        w->hero_spawned,w->bug_visible,w->hero_face_left,w->bug_face_left,w->ko_grounded,
        w->ko_bounced,(uint32_t)w->hero_pose,(uint32_t)w->bug_pose,w->player_hp,w->bug_hp,
        w->blocker_count,w->hero_attack_frame,w->bug_attack_frame,w->accepted_hit_mask,
        w->guarded_hit_mask,w->incoming_hit_mask,w->passive_started,w->passive_done};
    for(unsigned j=0;j<sizeof items/sizeof *items;++j) opening_hash_uint(&h,items[j]);
    opening_hash_float(&h,w->wave_remaining);
    opening_hash_vec(&h,w->hero);
    opening_hash_vec(&h,w->bug);
    for(unsigned j=0;j<OPENING_FOE_LIMIT;++j) {
        const OpeningFoeWitness *f=&w->foes[j];
        const uint32_t a[]={f->identity,f->frame,f->spawn_landings,(uint32_t)f->pose,f->hp,
            f->active,f->visible,f->blocks,f->grounded,f->entered,f->ko_down,f->face_left,
            f->playfield_restored};
        for(unsigned k=0;k<sizeof a/sizeof *a;++k) opening_hash_uint(&h,a[k]);
        opening_hash_vec(&h,f->position);
    }
    return h;
}
#endif
