#ifndef MARVEL_COOKED_ANIMATION_READ_H
#define MARVEL_COOKED_ANIMATION_READ_H
#include "cooked_scene_read.h"

typedef struct MarvelCookedRect { int32_t x,y,w,h; } MarvelCookedRect;
typedef struct MarvelCookedAnimatorMeta {
    size_t clips,palette_count,texture_count;
    int32_t base_texture_count;
    MarvelCookedBytes shader_palette;
} MarvelCookedAnimatorMeta;
typedef struct MarvelCookedClip {
    MarvelCookedBytes name;
    size_t frame_count;
    int32_t loop_frame;
    bool cycle_last,freeze_allowed_only;
} MarvelCookedClip;
typedef struct MarvelCookedFrame {
    MarvelCookedRect atlas_rect;
    float x,y,duration;
    bool freezable;
    uint8_t texture_id;
} MarvelCookedFrame;
typedef enum MarvelCookedMessageKind { MARVEL_COOKED_FRAME_SOUND,MARVEL_COOKED_FRAME_CUSTOM,MARVEL_COOKED_FRAME_STRING } MarvelCookedMessageKind;
typedef struct MarvelCookedFrameMessage {
    MarvelCookedMessageKind kind;
    int32_t custom_type;
    bool only_once;
    MarvelCookedBytes value;
} MarvelCookedFrameMessage;

typedef struct MarvelCookedAnimatorOps {
    void *ctx;
    bool (*anchor)(void *,size_t clip,size_t frame,size_t index,MarvelCookedBytes,float x,float y);
    bool (*hitbox)(void *,size_t clip,size_t frame,size_t index,bool attack,MarvelCookedRect,MarvelCookedBytes);
    bool (*message)(void *,size_t clip,size_t frame,size_t index,const MarvelCookedFrameMessage *);
    bool (*read_other_typed_message)(void *,size_t clip,size_t frame,size_t index,
                                     MarvelCookedBytes type,MarvelCookedReader *);
    bool (*frame)(void *,size_t clip,size_t frame,const MarvelCookedFrame *);
    bool (*clip)(void *,size_t clip,const MarvelCookedClip *);
    bool (*palette)(void *,size_t index,MarvelCookedBytes);
    bool (*texture)(void *,size_t index,MarvelCookedBytes);
} MarvelCookedAnimatorOps;

/* Stock Animator2dData stream after caller-owned decompression. The decoder
 * preserves the complete reader order and never reads texture pixels. IDs,
 * names and offsets refer to actual assets without fixture remapping. */
bool marvel_cooked_animator(MarvelCookedBytes,const MarvelCookedAnimatorOps *,MarvelCookedAnimatorMeta *);
#endif
