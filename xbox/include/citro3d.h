#pragma once
#include <3ds.h>
typedef enum {GPU_RGBA8=0,GPU_RGB8=1,GPU_RGBA5551=2,GPU_RGB565=3,GPU_RGBA4=4,GPU_LA8=5,GPU_HILO8=6,GPU_L8=7,GPU_A8=8,GPU_LA4=9,GPU_L4=10,GPU_A4=11,GPU_ETC1=12,GPU_ETC1A4=13} GPU_TEXCOLOR;
typedef struct {u16 width,height;GPU_TEXCOLOR fmt;u32 size;void*data;u8 filter;} C3D_Tex;
typedef struct {u16 width,height;int maxLevel;GPU_TEXCOLOR format;int type;bool onVram;} C3D_TexInitParams;
typedef struct {u16 width,height;void* colorBuf;} C3D_FrameBuf;
typedef struct { C3D_FrameBuf frameBuf; int logicalW,logicalH; float*depth; } C3D_RenderTarget;
typedef struct {u32 color;int rgb[3],alpha[3],rgbOp[3],alphaOp[3],rgbFunc,alphaFunc;} C3D_TexEnv;
enum {GPU_TEX_2D,GPU_TEXFACE_2D,GPU_NEAREST,GPU_LINEAR,GPU_ALWAYS,GPU_GEQUAL,GPU_GREATER,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_CONSTANT_ALPHA,GPU_ONE_MINUS_CONSTANT_ALPHA,GPU_PRIMARY_COLOR,GPU_TEXTURE0,GPU_CONSTANT,GPU_PREVIOUS,GPU_MODULATE,GPU_ADD,GPU_REPLACE,GPU_SUBTRACT,GPU_TEVOP_A_SRC_ALPHA,GPU_TEVOP_RGB_SRC_ALPHA,GPU_TEVOP_RGB_SRC_COLOR,GPU_RB_RGBA8};
enum { C3D_RGB=1,C3D_Alpha=2,C3D_Both=3,GPU_WRITE_COLOR=15,GPU_WRITE_DEPTH=16,GPU_WRITE_ALL=31,C3D_DEFAULT_CMDBUF_SIZE=131072,C3D_FRAME_SYNCDRAW=1 };
bool C3D_Init(size_t),C3D_FrameBegin(int);void C3D_Fini(void),C3D_FrameEnd(int),C3D_FrameSync(void);float C3D_GetProcessingTime(void),C3D_GetDrawingTime(void);
bool C3D_TexInit(C3D_Tex*,u16,u16,GPU_TEXCOLOR),C3D_TexInitWithParams(C3D_Tex*,void*,C3D_TexInitParams);
void C3D_TexSetFilter(C3D_Tex*,int,int),C3D_TexFlush(C3D_Tex*),C3D_TexDelete(C3D_Tex*),C3D_TexLoadImage(C3D_Tex*,const void*,int,int);
C3D_RenderTarget* C3D_RenderTargetCreate(int,int,int,int);void C3D_RenderTargetDelete(C3D_RenderTarget*);
void C3D_AlphaTest(bool,int,int),C3D_DepthTest(bool,int,int),C3D_BlendingColor(u32),C3D_AlphaBlend(int,int,int,int,int,int);
C3D_TexEnv* C3D_GetTexEnv(int);void C3D_TexEnvInit(C3D_TexEnv*),C3D_TexEnvColor(C3D_TexEnv*,u32),C3D_TexEnvFunc(C3D_TexEnv*,int,int),C3D_TexEnvOpAlpha(C3D_TexEnv*,int,int,int),C3D_TexEnvOpRgb(C3D_TexEnv*,int,int,int),C3D_TexEnvSrc(C3D_TexEnv*,int,int,int,int);
void C3D_SyncDisplayTransfer(const u32*,u32,u32*,u32,u32);
#define GX_BUFFER_DIM(x,y) (((y)<<16)|(x))
#define GX_TRANSFER_FLIP_VERT(x) ((x)<<0)
#define GX_TRANSFER_OUT_TILED(x) ((x)<<1)
#define GX_TRANSFER_RAW_COPY(x) ((x)<<3)
#define GX_TRANSFER_IN_FORMAT(x) ((x)<<8)
#define GX_TRANSFER_OUT_FORMAT(x) ((x)<<12)
#define GX_TRANSFER_SCALING(x) ((x)<<24)
enum {GX_TRANSFER_FMT_RGBA8=0,GX_TRANSFER_FMT_RGB565=3,GX_TRANSFER_SCALE_NO=0};
