#pragma once
#include <citro3d.h>
typedef struct {u16 width,height;float left,top,right,bottom;} Tex3DS_SubTexture;
typedef void* Tex3DS_Texture;
Tex3DS_Texture Tex3DS_TextureImport(const void*,size_t,C3D_Tex*,void*,bool);void Tex3DS_TextureFree(Tex3DS_Texture);
