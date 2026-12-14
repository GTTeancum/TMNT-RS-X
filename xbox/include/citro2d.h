#pragma once
#include <tex3ds.h>
typedef struct {C3D_Tex*tex;const Tex3DS_SubTexture*subtex;} C2D_Image;
typedef struct {u32 color;float blend;} C2D_Tint; typedef struct { C2D_Tint corners[4]; } C2D_ImageTint;
enum {C2D_DEFAULT_MAX_OBJECTS=4096,C2D_TintSolid,C2D_TintMult,C2D_TintLuma,C2D_WithColor=1,C2D_WordWrap=2};
typedef void* C2D_TextBuf;typedef struct { const char *text;float width,lines; } C2D_Text;
static inline u32 C2D_Color32(u8 r,u8 g,u8 b,u8 a){return r|((u32)g<<8)|((u32)b<<16)|((u32)a<<24);}
static inline u32 C2D_Color32f(float r,float g,float b,float a){return C2D_Color32((u8)(r*255),(u8)(g*255),(u8)(b*255),(u8)(a*255));}
static inline void C2D_PlainImageTint(C2D_ImageTint *t,u32 c,float b){for(int i=0;i<4;i++)t->corners[i]=(C2D_Tint){c,b};}
static inline void C2D_AlphaImageTint(C2D_ImageTint *t,float a){C2D_PlainImageTint(t,C2D_Color32f(1,1,1,a),0.f);}
bool C2D_Init(size_t);void C2D_Prepare(void),C2D_Fini(void),C2D_Flush(void),C2D_SceneBegin(C3D_RenderTarget*),C2D_SceneSize(float,float,bool),C2D_TargetClear(C3D_RenderTarget*,u32),C2D_SetTintMode(int);
C3D_RenderTarget* C2D_CreateScreenTarget(int,int);bool C2D_DrawImageAt(C2D_Image,float,float,float,const C2D_ImageTint*,float,float),C2D_DrawImageAtRotated(C2D_Image,float,float,float,float,const C2D_ImageTint*,float,float),C2D_DrawRectSolid(float,float,float,float,float,u32);
C2D_TextBuf C2D_TextBufNew(size_t);void C2D_TextBufClear(C2D_TextBuf);const char* C2D_TextParse(C2D_Text*,C2D_TextBuf,const char*);void C2D_TextOptimize(C2D_Text*),C2D_TextGetDimensions(const C2D_Text*,float,float,float*,float*),C2D_DrawText(const C2D_Text*,int,float,float,float,float,float,...);
