/* SPDX-License-Identifier: GPL-3.0-or-later
 * Experimental Xbox GPU backend with fixed 24-bit depth. */
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <string.h>
#include <stdint.h>
#include "driver.h"
#include "whole-api.h"
static void *nvPage[2];
static unsigned nvPageNext;
static uint32_t *finishDisplay(uint32_t*,unsigned,unsigned);
extern uint64_t svcGetSystemTick(void);
extern void *nvlOffscreenDepth(void);
extern unsigned nvlOffscreenDmaBytes(void);
typedef struct{float x,y,z,w,u,v,o,q;} GpuVert;
static GpuVert *vDisplay;
static GpuVert *vertices;
static uint32_t (*gpuPal)[256];
static bool initialized,poisoned;
static uint32_t pa(const void*p){return MmGetPhysicalAddress((void*)p)&0x03ffffffu;}
bool nvlOwnerPage(uint32_t physical){
    if(!initialized||!physical)return false;
    return (nvPage[0]&&pa(nvPage[0])==physical)||(nvPage[1]&&pa(nvPage[1])==physical);
}
unsigned nvl_drv_room(void){
    MM_STATISTICS q={0};q.Length=sizeof(q);
    return NT_SUCCESS(MmQueryStatistics(&q))?(unsigned)q.AvailablePages*4096u:0;
}
void *nvl_drv_memory(unsigned bytes,unsigned reserve){
    unsigned room=nvl_drv_room();
    if(!bytes||bytes>4u*1024u*1024u||room<reserve||room-reserve<bytes)return NULL;
    return MmAllocateContiguousMemoryEx(bytes,0,0x03ffb000,4096,PAGE_READWRITE|PAGE_WRITECOMBINE);
}
void nvl_drv_free(void *p){if(p&&!poisoned)MmFreeContiguousMemory(p);}
void nvl_drv_before(void *ignore){(void)ignore;__asm__ volatile("sfence":::"memory");}
static unsigned lg(unsigned v){unsigned n=0;while(v>1){n++;v>>=1;}return n;}
static uint32_t bits(uint32_t m,unsigned v){return m&((uint32_t)v<<__builtin_ctz(m));}
static unsigned cmp(unsigned n){return n==NV2_CMP_GE?0x206:n==NV2_CMP_GT?0x204:0x207;}
static bool waitIdle(void){
    DWORD begin=GetTickCount();
    while(pb_busy()){
      if(GetTickCount()-begin>2500)return false;
      Sleep(0);
    }
    __asm__ volatile("sfence":::"memory");
    return true;
}

static uint32_t *attribute(uint32_t *p,unsigned slot,unsigned width,unsigned offset){
    uint32_t f=bits(NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE,NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F)
        |bits(NV097_SET_VERTEX_DATA_ARRAY_FORMAT_SIZE,width)
        |bits(NV097_SET_VERTEX_DATA_ARRAY_FORMAT_STRIDE,sizeof(GpuVert));
    p=pb_push1(p,NV097_SET_VERTEX_DATA_ARRAY_FORMAT+4*slot,f);
    return pb_push1(p,NV097_SET_VERTEX_DATA_ARRAY_OFFSET+4*slot,pa((const uint8_t*)vertices+offset));
}
static bool startShader(void){
    static const uint32_t shader[]={
#include "pixel.inl"
    };
    uint32_t *p=pb_begin();
    p=pb_push1(p,NV097_SET_TRANSFORM_PROGRAM_START,0);
    p=pb_push1(p,NV097_SET_TRANSFORM_EXECUTION_MODE,
         bits(NV097_SET_TRANSFORM_EXECUTION_MODE_MODE,NV097_SET_TRANSFORM_EXECUTION_MODE_MODE_PROGRAM)
        |bits(NV097_SET_TRANSFORM_EXECUTION_MODE_RANGE_MODE,NV097_SET_TRANSFORM_EXECUTION_MODE_RANGE_MODE_PRIV));
    p=pb_push1(p,NV097_SET_TRANSFORM_PROGRAM_CXT_WRITE_EN,0);
    p=pb_push1(p,NV097_SET_TRANSFORM_PROGRAM_LOAD,0);
    for(unsigned i=0;i<sizeof shader/sizeof(shader[0]);i+=4){
        pb_push(p++,NV097_SET_TRANSFORM_PROGRAM,4);memcpy(p,shader+i,16);p+=4;
    }
    pb_push(p++,NV097_SET_VERTEX_DATA_ARRAY_FORMAT,16);
    for(unsigned i=0;i<16;i++)*p++=NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F;
    p=attribute(p,0,4,0);p=attribute(p,9,4,16);
    p=pb_push1(p,NV097_SET_CULL_FACE_ENABLE,0);
    p=pb_push1(p,NV097_SET_LIGHTING_ENABLE,0);
    p=pb_push1(p,NV097_SET_FOG_ENABLE,0);
    p=pb_push1(p,NV097_SET_DITHER_ENABLE,0);
    p=pb_push1(p,NV097_SET_FOG_COLOR,0);
    p=pb_push1(p,NV20_TCL_PRIMITIVE_3D_MULTISAMPLE,0xffff0000u);
    p=pb_push1(p,NV20_TCL_PRIMITIVE_3D_COLOR_LOGIC_OP_ENABLE,0);
    p=pb_push1(p,NV097_SET_COMBINER_CONTROL,1);
    p=pb_push1(p,NV097_SET_COMBINER_SPECULAR_FOG_CW0,0x00000008u);
    p=pb_push1(p,NV097_SET_COMBINER_SPECULAR_FOG_CW1,0x00001800u);
    p=pb_push1(p,NV097_SET_SHADER_STAGE_PROGRAM,NV097_SET_SHADER_STAGE_PROGRAM_STAGE0_2D_PROJECTIVE);
    p=pb_push1(p,NV097_SET_SHADER_OTHER_STAGE_INPUT,0);
    for(unsigned i=1;i<4;i++)p=pb_push1(p,NV097_SET_TEXTURE_CONTROL0+0x40*i,0);
    p=pb_push1(p,NV097_SET_DEPTH_TEST_ENABLE,1);
    p=pb_push1(p,NV097_SET_CONTROL0,NV097_SET_CONTROL0_Z_FORMAT_FIXED|NV097_SET_CONTROL0_TEXTURE_PERSPECTIVE_ENABLE);
    p=pb_push1(p,NV097_SET_STENCIL_TEST_ENABLE,0);
    p=pb_push1(p,NV097_SET_POLY_OFFSET_FILL_ENABLE,0);
    p=pb_push2(p,NV097_SET_CLIP_MIN,0u,0x4b7fffffu);
    p=pb_push1(p,NV097_SET_BLEND_EQUATION,0x8006);
    p=pb_push1(p,NV097_SET_BLEND_FUNC_SFACTOR,0x302);
    p=pb_push1(p,NV097_SET_BLEND_FUNC_DFACTOR,0x303);
    p=pb_push1(p,NV097_WAIT_FOR_IDLE,0);
    pb_end(p);
    return waitIdle();
}
bool nvl_drv_start(uint32_t **rawrgba,uint32_t **rawD24,unsigned *physicalBytes){
    if(initialized||poisoned||!rawrgba||!rawD24||XVideoGetMode().bpp!=32||!XVideoGetFB()||nvl_drv_room()<8u*1024u*1024u)return false;
    const unsigned roomBefore=nvl_drv_room();
    /* Acquire objects before touching PGRAPH. An allocation failure has no GPU side effects. */
    vertices=nvl_drv_memory(sizeof(GpuVert)*4*(NVL_VERTEX_COMMANDS+1u),7u*1024u*1024u);
    gpuPal=nvl_drv_memory(sizeof(*gpuPal)*NVL_PALETTES,7u*1024u*1024u);
    if(!vertices||!gpuPal){nvl_drv_free(vertices);nvl_drv_free(gpuPal);return false;}
    for(unsigned i=0;i<2;i++)nvPage[i]=nvl_drv_memory(640u*480u*4u,10u*1024u*1024u);
    if(!nvPage[0]||!nvPage[1]) {
      nvl_drv_free(nvPage[0]); nvl_drv_free(nvPage[1]);nvl_drv_free(vertices);nvl_drv_free(gpuPal);return false;
    }
    vDisplay=vertices+NVL_VERTEX_COMMANDS*4;
    pb_size(128u*1024u);
    int ret=pb_init();
    if(ret){DbgPrint("TMNXGPU|bootstrap_failed|pb=%d\n",ret);nvl_drv_free(vertices);nvl_drv_free(gpuPal);nvl_drv_free(nvPage[0]); nvl_drv_free(nvPage[1]);poisoned=true;return false;}
    if(!pb_back_buffer()||!nvlOffscreenDepth()||pb_back_buffer_height()!=240||pb_back_buffer_pitch()!=1600||!startShader()){
        /* Pointer addresses are unpublished, never use them for the CPU game. */
        DbgPrint("TMNXGPU|setup_failed\n");poisoned=true;return false;
    }
    initialized=true;
    *rawrgba=(uint32_t*)pb_back_buffer();*rawD24=nvlOffscreenDepth();
    if(physicalBytes)*physicalBytes=nvlOffscreenDmaBytes();
    DbgPrint("TMNTOWNER|alloc|room_before=%u|room_after=%u|gpu_offscreen_c_z=%u|gpu_scanout_pages=%u|vertex_payload=%u|palette_payload=%u|push_payload=%u|old_cpu_color_depth=%u|old_cpu_scanout=%u\n",
      roomBefore,nvl_drv_room(),nvlOffscreenDmaBytes(),2u*640u*480u*4u,
      (unsigned)(sizeof(GpuVert)*4*(NVL_VERTEX_COMMANDS+1u)),(unsigned)(sizeof(*gpuPal)*NVL_PALETTES),
      (128u+8u)*1024u,2u*400u*240u*4u,640u*480u*4u);
    return true;
}
void nvl_drv_close(void){
    if(!initialized||poisoned)return;
    if(!tmnxWholeCpuScanout()){
      DbgPrint("TMNTOWNER|reject|reason=cpu_restore_timeout_no_deallocation\n");
      /* Keep CRTC backing alive until process teardown. */
      return;
    }
    pb_kill();initialized=false;
    nvl_drv_free(vertices);nvl_drv_free(gpuPal);nvl_drv_free(nvPage[0]); nvl_drv_free(nvPage[1]);
}
static void vertex(const Nv2Draw*d,unsigned index){
    GpuVert *b=vertices+index*4;
    const float z=(float)d->z24;
    const bool swap=(d->mask&NV2_SWAP_UV)!=0;
    b[0]=(GpuVert){d->x0,d->y0,z,1,swap?d->v0:d->u0,swap?d->u0:d->v0,0,1};
    b[1]=(GpuVert){d->x1,d->y0,z,1,swap?d->v0:d->u1,swap?d->u1:d->v0,0,1};
    b[2]=(GpuVert){d->x1,d->y1,z,1,swap?d->v1:d->u1,swap?d->u1:d->v1,0,1};
    b[3]=(GpuVert){d->x0,d->y1,z,1,swap?d->v1:d->u0,swap?d->u0:d->v1,0,1};
}
bool nvl_whole_run(const NvlQueued *q,unsigned n,const uint32_t palette[NVL_PALETTES][256],unsigned np,const NvlSeed *whole,uint32_t *screen,uint64_t *pack_ticks){
    const uint64_t begin=svcGetSystemTick();
    if(!initialized||poisoned||!q||!screen||!whole||n>NVL_VERTEX_COMMANDS||np>NVL_PALETTES)return false;
    for(unsigned i=0;i<n;i++) if(!q[i].texels||
        (q[i].format==NV2_P8 && q[i].spec.pal>=np)||
        (q[i].format!=NV2_P8&&q[i].format!=NV2_A8&&q[i].format!=NVL_PATCH_ARGB))return false;
    for(unsigned i=0;i<n;i++)vertex(&q[i].spec,i);
    /* Raw CPU RGBA is the storage ABI. For binary-alpha commutative channel
       factors the per-channel hardware operation written in ARGB registers
       represents the same raw bytes; there is no R/B swap at the handoff. */
    if(np)memcpy(gpuPal,palette,np*sizeof(*gpuPal));
    vDisplay[0]=(GpuVert){0,48,0,1,0,0,0,1};
    vDisplay[1]=(GpuVert){640,48,0,1,400,0,0,1};
    vDisplay[2]=(GpuVert){640,432,0,1,400,240,0,1};
    vDisplay[3]=(GpuVert){0,432,0,1,0,240,0,1};
    nvl_drv_before(NULL);
    pb_reset();
    uint32_t*p=pb_begin();
    if(whole){
        p=pb_push1(p,NV097_SET_COLOR_MASK,0x01010101u);
        p=pb_push1(p,NV097_SET_DEPTH_MASK,1u);
        p=pb_push1(p,NV097_SET_CLEAR_RECT_HORIZONTAL,(NV2_W-1u)<<16);
        p=pb_push1(p,NV097_SET_CLEAR_RECT_VERTICAL,(NV2_H-1u)<<16);
        p=pb_push1(p,NV097_SET_ZSTENCIL_CLEAR_VALUE,whole->canonicalD24<<8);
        p=pb_push1(p,NV097_SET_COLOR_CLEAR_VALUE,whole->rawColor);
        p=pb_push1(p,NV097_CLEAR_SURFACE,NV097_CLEAR_SURFACE_Z|NV097_CLEAR_SURFACE_COLOR);
    }
    /* No SDK target change here: it can restore W depth or implicit CRTC ownership. */
    uint32_t last[13]={0};bool first=true;
    for(unsigned i=0;i<n;i++){
        const NvlQueued *r=q+i;const Nv2Draw*d=&r->spec;
        const bool patch=r->format==NVL_PATCH_ARGB;
        const unsigned texFormat=patch?NV097_SET_TEXTURE_FORMAT_COLOR_LU_IMAGE_A8R8G8B8:r->format;
        const unsigned lw=patch?lg(2u*r->width-1u):lg(r->width);
        const unsigned lh=patch?lg(2u*r->height-1u):lg(r->height);
        const uint32_t pp=patch?(((4u*r->width+63u)&~63u)<<16):0;
        uint32_t pfmt=1u|NV097_SET_TEXTURE_FORMAT_BORDER_SOURCE|2u<<4|
            texFormat<<8|1u<<16|lw<<20|lh<<24;
        const uint32_t cm=(d->mask&NV2_MASK_C)?0x01010101u:0u;
        uint32_t v[]={pa(r->texels),pfmt,0x00030303u,NV097_SET_TEXTURE_CONTROL0_ENABLE,pp,
         (1u<<16)|(1u<<24),((uint32_t)r->width<<16)|r->height,
         r->format==NV2_P8?pa(gpuPal[d->pal]):0u,d->aFunc!=NV2_CMP_ALWAYS,(cmp(d->aFunc)<<8)|d->aRef,
         cmp(d->zFunc),((d->mask&NV2_MASK_Z)!=0)|(cm?2u:0u)|(patch?4u:0u),(d->mask&8u)?1u:0x302u};
        static const unsigned method[]={NV097_SET_TEXTURE_OFFSET,NV097_SET_TEXTURE_FORMAT,NV097_SET_TEXTURE_ADDRESS,
         NV097_SET_TEXTURE_CONTROL0,NV097_SET_TEXTURE_CONTROL1,NV097_SET_TEXTURE_FILTER,NV097_SET_TEXTURE_IMAGE_RECT,
         NV097_SET_TEXTURE_PALETTE,NV097_SET_ALPHA_TEST_ENABLE,0,NV097_SET_DEPTH_FUNC,0,NV097_SET_BLEND_FUNC_SFACTOR};
        for(unsigned k=0;k<13;k++)if(first||last[k]!=v[k]){
          last[k]=v[k];
          if(k==9){p=pb_push1(p,NV097_SET_ALPHA_FUNC,v[k]>>8);p=pb_push1(p,NV097_SET_ALPHA_REF,v[k]&255u);}
          else if(k==11){p=pb_push1(p,NV097_SET_DEPTH_MASK,v[k]&1u);p=pb_push1(p,NV097_SET_COLOR_MASK,(v[k]&2u)?0x01010101u:0u);p=pb_push1(p,NV097_SET_BLEND_ENABLE,(v[k]&2u)!=0&&(v[k]&4u)==0);}
          else p=pb_push1(p,method[k],v[k]);
        }
        first=false;
        p=pb_push1(p,NV097_SET_BEGIN_END,NV097_SET_BEGIN_END_OP_QUADS);
        p=pb_push1(p,0x40000000|NV097_DRAW_ARRAYS,(3u<<24)|(i*4u));
        p=pb_push1(p,NV097_SET_BEGIN_END,NV097_SET_BEGIN_END_OP_END);
    }
    const unsigned next=nvPageNext^1u, dst=pa(nvPage[next]);
    if((VIDEOREG(0x00600800u)&0x03ffffffu)==dst){poisoned=true;return false;}
    p=finishDisplay(p,pa(pb_back_buffer()),dst);
    p=pb_push1(p,NV097_WAIT_FOR_IDLE,0);pb_end(p);
    if(pack_ticks)*pack_ticks=svcGetSystemTick()-begin;
    if(!waitIdle()){poisoned=true;return false;}
    *screen=dst;nvPageNext=next;
    return true;
}

/* Exceptional diagnostic/direct top-frame reader only, never normal clear/draw/present. */
bool nvl_whole_read(uint32_t *rgba,uint32_t*d24){
  if(!initialized||poisoned||!waitIdle())return false;
  const volatile uint32_t*c=(const volatile uint32_t*)pb_back_buffer(),*z=nvlOffscreenDepth();
  for(unsigned i=0;i<400u*240u;i++){uint32_t x=c[i];rgba[i]=(x&0xff00ff00u)|((x>>16)&255u)|((x&255u)<<16);d24[i]=z[i]>>8;}
  return true;
}
static uint32_t *drawSurface(uint32_t *p,unsigned dma,unsigned offset,
                            unsigned w,unsigned h,unsigned pitch)
{
    p=pb_push1(p,NV097_SET_CONTEXT_DMA_COLOR,dma);
    p=pb_push2(p,NV097_SET_SURFACE_CLIP_HORIZONTAL,w<<16,h<<16);
    p=pb_push1(p,NV097_SET_SURFACE_FORMAT,
        bits(NV097_SET_SURFACE_FORMAT_COLOR,NV097_SET_SURFACE_FORMAT_COLOR_LE_A8R8G8B8)|
        bits(NV097_SET_SURFACE_FORMAT_ZETA,NV097_SET_SURFACE_FORMAT_ZETA_Z24S8)|
        bits(NV097_SET_SURFACE_FORMAT_TYPE,NV097_SET_SURFACE_FORMAT_TYPE_PITCH));
    return pb_push3(p,NV097_SET_SURFACE_PITCH,1600u<<16|pitch,offset,0u);
}
static uint32_t *clipDisplay(uint32_t*p,unsigned w,unsigned h){
#ifdef TMNX_SINGLE_ARGB
    /* nxdk initialized the independent viewport clip to 400x240. Setting only
     * SURFACE_CLIP does not override it; match pbkit's inclusive bitmap clip.
     * Writing slot zero defines subsequent slots in order on supported Kelvin. */
    p=pb_push1(p,NV097_SET_WINDOW_CLIP_TYPE,0);
    for(unsigned i=0;i<8;i++){
        p=pb_push1(p,NV097_SET_WINDOW_CLIP_HORIZONTAL+4*i,(w-1u)<<16);
        p=pb_push1(p,NV097_SET_WINDOW_CLIP_VERTICAL+4*i,(h-1u)<<16);
    }
#else
    (void)w;(void)h;
#endif
    return p;
}
static uint32_t *clearColor(uint32_t*p,unsigned value,unsigned w,unsigned h){
    p=pb_push1(p,NV097_SET_COLOR_MASK,0x01010101u);
    p=pb_push1(p,NV097_SET_CLEAR_RECT_HORIZONTAL,(w-1u)<<16);
    p=pb_push1(p,NV097_SET_CLEAR_RECT_VERTICAL,(h-1u)<<16);
    p=pb_push1(p,NV097_SET_COLOR_CLEAR_VALUE,value);
    return pb_push1(p,NV097_CLEAR_SURFACE,NV097_CLEAR_SURFACE_COLOR);
}
static uint32_t *finishDisplay(uint32_t *p,unsigned src,unsigned dst){
    /* Retirement/order across render-target->texture alias, entirely on GPU.
       The display copy remains on the GPU; no CPU mapping. */
    p=pb_push1(p,NV097_WAIT_FOR_IDLE,0);
    p=pb_push1(p,NV097_SET_DEPTH_TEST_ENABLE,0);
    p=pb_push1(p,NV097_SET_DEPTH_MASK,0);
    p=pb_push1(p,NV097_SET_STENCIL_TEST_ENABLE,0);
    p=drawSurface(p,3,dst,640,480,2560);
    p=clipDisplay(p,640,480);
    p=clearColor(p,0xff000000u,640,480);
    p=pb_push1(p,NV097_SET_ALPHA_TEST_ENABLE,0);
    p=pb_push1(p,NV097_SET_BLEND_ENABLE,0);
    /* G = unsigned-invert of zero => output A=255, matching HAL scanout. */
    p=pb_push1(p,NV097_SET_COMBINER_SPECULAR_FOG_CW1,(1u<<13));
    p=pb_push1(p,NV097_SET_TEXTURE_OFFSET,src);
#ifdef TMNX_SINGLE_ARGB
    /* Store actual native ARGB in this GPU-only path, instead of depending
       on an emulator-defined cross-format reinterpretation. */
    const unsigned packed=NV097_SET_TEXTURE_FORMAT_COLOR_LU_IMAGE_A8R8G8B8;
#else
    const unsigned packed=NV097_SET_TEXTURE_FORMAT_COLOR_LU_IMAGE_A8B8G8R8;
#endif
    p=pb_push1(p,NV097_SET_TEXTURE_FORMAT,1u|NV097_SET_TEXTURE_FORMAT_BORDER_SOURCE|2u<<4|
               packed<<8|1u<<16|9u<<20|8u<<24);
    p=pb_push1(p,NV097_SET_TEXTURE_ADDRESS,0x00030303u);
    p=pb_push1(p,NV097_SET_TEXTURE_CONTROL0,NV097_SET_TEXTURE_CONTROL0_ENABLE);
    p=pb_push1(p,NV097_SET_TEXTURE_CONTROL1,1600u<<16);
    p=pb_push1(p,NV097_SET_TEXTURE_FILTER,(1u<<16)|(1u<<24));
    p=pb_push1(p,NV097_SET_TEXTURE_IMAGE_RECT,(400u<<16)|240u);
    p=pb_push1(p,NV097_SET_BEGIN_END,NV097_SET_BEGIN_END_OP_QUADS);
    p=pb_push1(p,0x40000000|NV097_DRAW_ARRAYS,(3u<<24)|(4u*NVL_VERTEX_COMMANDS));
    p=pb_push1(p,NV097_SET_BEGIN_END,NV097_SET_BEGIN_END_OP_END);
    p=pb_push1(p,NV097_WAIT_FOR_IDLE,0);
    /* Restore immediately for next proved offscreen frame, not via SDK
       draw-buffer routine that would reset integer depth to W. */
    p=drawSurface(p,9,0u,400,240,1600);
    p=clipDisplay(p,400,240);
    p=pb_push1(p,NV097_SET_COMBINER_SPECULAR_FOG_CW1,0x00001800u);
    p=pb_push1(p,NV097_SET_DEPTH_TEST_ENABLE,1);

    return p;
}
