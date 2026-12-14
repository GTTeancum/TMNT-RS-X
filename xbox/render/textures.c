/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "texel.h"
#include "lz11.h"
#include <string.h>
#include <stdio.h>

static const uint8_t bitsPerPixel[]={32,24,16,16,16,16,16,8,8,8,4,4,4,8};
static size_t texBytes(unsigned w,unsigned h,GPU_TEXCOLOR f) {
    if((unsigned)f>=sizeof(bitsPerPixel)||w<8||h<8||w>1024||h>1024||(w&(w-1))||(h&(h-1))) return 0;
    return (w*h*bitsPerPixel[f])/8;
}
/* One reusable ETC decode stays valid until CPU-written graphics are
   published by the source game's ordinary flush/lifetime API. A global epoch
   (including unrelated data) is deliberately conservative, and does not
   allocate memory per texture or per upload. Acquire/release handles the
   original game streaming worker completing a data transfer on another thread. */
static uint32_t textureEpoch = 1;
uint32_t tmnxTextureEpoch(void) { return __atomic_load_n(&textureEpoch,__ATOMIC_ACQUIRE); }
void tmnxTextureCacheFlush(const void *p,size_t n) {
    if(p&&n)__atomic_add_fetch(&textureEpoch,1u,__ATOMIC_RELEASE);
}
static size_t allocated,texturePeak;
static uint32_t textureOom,textureInvalid;
#include "resident.inl"
size_t tmnxTextureAllocated(void) {return allocated;}
void tmnxTextureBudget(size_t *peak,uint32_t *oom,uint32_t *invalid) {
    if(peak)*peak=texturePeak;
    if(oom)*oom=textureOom;
    if(invalid)*invalid=textureInvalid;
}
bool C3D_TexInitWithParams(C3D_Tex *t,void *unused,C3D_TexInitParams p) {
    (void)unused;
    size_t size=p.maxLevel==0?texBytes(p.width,p.height,p.format):0;
    void *data=size?linearAlloc(size):NULL;
    if(!data){if(size)++textureOom;else ++textureInvalid;return false;}
    allocated+=size;if(allocated>texturePeak)texturePeak=allocated;
    tmnxTextureCacheFlush(data,size);
    *t=(C3D_Tex){.width=p.width,.height=p.height,.fmt=p.format,.size=(uint32_t)size,.data=data,.filter=GPU_NEAREST};
    return true;
}
bool C3D_TexInit(C3D_Tex *t,u16 w,u16 h,GPU_TEXCOLOR f) {
    return C3D_TexInitWithParams(t,NULL,(C3D_TexInitParams){.width=w,.height=h,.format=f,.type=GPU_TEX_2D});
}
void C3D_TexSetFilter(C3D_Tex*t,int mag,int min) {t->filter=mag==GPU_LINEAR||min==GPU_LINEAR?GPU_LINEAR:GPU_NEAREST;}
void C3D_TexFlush(C3D_Tex*t) {if(t)tmnxTextureCacheFlush(t->data,t->size);}
void C3D_TexLoadImage(C3D_Tex*t,const void *src,int face,int level) {
    if(t&&t->data&&src&&face==GPU_TEXFACE_2D&&level==0){
      if(tmnxTdLookup(t->data)){
        /* No normal cooked sprite is CPU-written. Retain real C3D public
           update semantics should an original future caller replace it. */
        void*p=linearAlloc(t->size);if(!p){++textureOom;return;}
        memcpy(p,src,t->size);td_release(t->data);t->data=p;allocated+=t->size;
        if(allocated>texturePeak)texturePeak=allocated;C3D_TexFlush(t);return;
      }
      memcpy(t->data,src,t->size);C3D_TexFlush(t);}
}
extern void tmnxRenderForgetETC(const C3D_Tex*);
void __real_C3D_TexDelete(C3D_Tex *t) {
    tmnxRenderForgetETC(t);
    if(t&&t->data&&td_release(t->data)){memset(t,0,sizeof(*t));return;}
    if(t&&t->data) {tmnxTextureCacheFlush(t->data,t->size);linearFree(t->data);allocated-=t->size;memset(t,0,sizeof(*t));}
}
extern void __wrap_C3D_TexDelete(C3D_Tex*);
void C3D_TexDelete(C3D_Tex*t) {C2D_Flush();__wrap_C3D_TexDelete(t);}

/* Tex3DS auto compression can select any of these. All cursor boundaries checked
   before reading; invalid trees or references cannot get past the output window. */
bool tmnxTextureDecompress(const uint8_t*in,size_t n,uint8_t*out,size_t sz) {
    if(n<4) return false;
    unsigned kind=in[0]&127, head=(in[0]&128)?8:4;
    if(n<head) return false;
    size_t len=in[1]|((unsigned)in[2]<<8)|((unsigned)in[3]<<16);
    if(head==8) len|=(size_t)in[4]<<24;
    if(len!=sz || (head==8&&(in[5]||in[6]||in[7])))return false;
    in+=head;n-=head;
    if(kind==0){if(n<sz)return false;memcpy(out,in,sz);return true;}
    if(kind==0x11) return lz11Decode(in,n,out,sz);
    size_t pos=0, k=0;
    if(kind==0x30) {
        while(pos<sz){
            if(k>=n) return false;
            unsigned h=in[k++], count=(h&127)+((h&128)?3:1);
            if(count>sz-pos)return false;
            if(h&128){if(k>=n)return false;memset(out+pos,in[k++],count);}
            else{if(count>n-k)return false;memcpy(out+pos,in+k,count);k+=count;}
            pos+=count;
        }
    }else if(kind==0x10){
        while(pos<sz){
            if(k>=n) return false;
            unsigned flag=in[k++];
            for(unsigned mask=128;mask&&pos<sz;mask>>=1){
                if(mask&flag){
                    if(n-k<2)return false;
                    unsigned count=(in[k]>>4)+3, dist=((in[k]&15)<<8)+in[k+1]+1;
                    k+=2;if(dist>pos||count>sz-pos)return false;
                    while(count--){out[pos]=out[pos-dist];pos++;}
                }else {if(k>=n)return false;out[pos++]=in[k++];}
            }
        }
    }else if(kind==0x24||kind==0x28){
        if(!n)return false;
        size_t treeBytes=((size_t)in[0]+1)*2,node=1;
        if(treeBytes>n)return false;
        k=treeBytes;
        bool highNibble=false;
        while(pos<sz){
            if(n-k<4)return false;
            uint32_t bits=rd32(in+k);k+=4;
            for(uint32_t bit=0x80000000u;bit&&pos<sz;bit>>=1){
                if(node>=treeBytes)return false;
                unsigned descriptor=in[node], branch=(bits&bit)!=0;
                size_t child=(node&~1u)+2u*((descriptor&63)+1u)+branch;
                if(child>=treeBytes)return false;
                if(descriptor&(128u>>branch)){
                    unsigned value=in[child];node=1;
                    if(kind==0x28)out[pos++]=(uint8_t)value;
                    else{
                        if(value>15)return false;
                        if(highNibble)out[pos++]|=(uint8_t)(value<<4);
                        else out[pos]=(uint8_t)value;
                        highNibble=!highNibble;
                    }
                } else node=child;
            }
        }
    }else return false;
    return true;
}

Tex3DS_Texture Tex3DS_TextureImport(const void *input,size_t n,C3D_Tex*t,void *unused,bool vram) {
    (void)unused;
    const uint8_t*b=input;
    if(!b||n<5||(b[2]&0xc0)||b[4])return NULL;
    size_t count=rd16(b),dataAt=5+count*12;
    if(dataAt>=n)return NULL;
    C3D_TexInitParams p={.width=(u16)(8u<<(b[2]&7)),.height=(u16)(8u<<((b[2]>>3)&7)),.format=(GPU_TEXCOLOR)b[3],.type=GPU_TEX_2D,.onVram=vram};
    if(!C3D_TexInitWithParams(t,NULL,p))return NULL;
    if(!tmnxTextureDecompress(b+dataAt,n-dataAt,t->data,t->size)){__real_C3D_TexDelete(t);return NULL;}
    /* Upstream uses only texture existence and frees metadata immediately. */
    void *handle=malloc(1);
    if(!handle)__real_C3D_TexDelete(t);
    return handle;
}
void Tex3DS_TextureFree(Tex3DS_Texture t) {free(t);}

/* Decode the ETC blocks once per video draw, not once per filtered texel.
   The PICA word is little endian; ETC selector bits run down columns. */
static void decodeBlock(const uint8_t*p,const uint8_t*alpha,uint32_t*out,unsigned stride) {
    static const uint8_t delta[8][2]={{2,8},{5,17},{9,29},{13,42},{18,60},{24,80},{33,106},{47,183}};
    unsigned lo=rd32(p),hi=rd32(p+4);
    int rgb[2][3];
    bool differential=(hi&2)!=0;
    for(int j=0;j<3;++j){
        unsigned v=(hi>>(24-j*8))&255;
        if(differential){
            int off=(int)(v&7);if(off>=4)off-=8;
            unsigned base=v>>3;int b=(int)base+off;
            rgb[0][j]=(int)expand5(base);
            rgb[1][j]=(int)expand5(b<0?0:b>31?31:(unsigned)b);
        }else {rgb[0][j]=(int)expand4(v>>4);rgb[1][j]=(int)expand4(v&15);}
    }
    unsigned table[2]={(hi>>5)&7,(hi>>2)&7};
    uint32_t shades[2][4];
    for(unsigned s=0;s<2;s++)for(unsigned q=0;q<4;q++){
        int amount=delta[table[s]][q&1];if(q&2)amount=-amount;
        shades[s][q]=rgba(sat(rgb[s][0]+amount),sat(rgb[s][1]+amount),sat(rgb[s][2]+amount),255);
    }
    for(unsigned y=0;y<4;y++)for(unsigned x=0;x<4;x++){
        unsigned i=x*4+y, s=((hi&1)?y:x)>>1, q=((lo>>i)&1)|((lo>>(i+15))&2);
        unsigned color=shades[s][q];
        if(alpha)color=(color&0xffffffu)|(expand4((alpha[i>>1]>>((i&1)*4))&15)<<24);
        out[y*stride+x]=color;
    }
}
void tmnxDecodeETC(const C3D_Tex*t,uint32_t *out) {
    const uint8_t*p=t->data;
    bool alpha=t->fmt==GPU_ETC1A4;
    for(unsigned y=0;y<t->height;y+=8)for(unsigned x=0;x<t->width;x+=8)
        for(unsigned v=0;v<8;v+=4)for(unsigned u=0;u<8;u+=4){
            decodeBlock(p+(alpha?8:0),alpha?p:NULL,out+(y+v)*t->width+x+u,t->width);
            p+=alpha?16:8;
        }
}

#include "etc-region.inl"
