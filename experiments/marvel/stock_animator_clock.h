#ifndef MARVEL_STOCK_ANIMATOR_CLOCK_H
#define MARVEL_STOCK_ANIMATOR_CLOCK_H
#include "cooked_animation_read.h"

typedef struct MarvelStockAnimator {
    int32_t clip,frame,loop_frame;
    float play_speed,delay,time_to_frame,blink_timer,blink_time;
    unsigned blink_type;
    bool has_data,paused,visible,finished,just_changed,reverse,looped_once;
    bool cycle_last,freeze_allowed_only,is_blinking;
    uintptr_t looping_sound; /* actual native cue handle, zero means none */
} MarvelStockAnimator;
typedef struct MarvelStockAnimFrame {
    float duration;
    const MarvelCookedFrameMessage *messages;
    size_t message_count;
} MarvelStockAnimFrame;
typedef struct MarvelStockAnimOps {
    void *ctx;
    bool (*clip)(void *,int32_t index,MarvelCookedClip *);
    bool (*frame)(void *,int32_t clip,int32_t frame,MarvelStockAnimFrame *);
    bool (*allow_frame_messages)(void *); /* animator enabled, scene not disabled, not editor */
    bool (*audio_messages_enabled)(void *);
    bool (*is_audible_on_screen)(void *);
    bool (*is_loading)(void *);
    bool (*resolve_sound)(void *,MarvelCookedBytes,uintptr_t *,bool *is_looped);
    bool (*play_sound_default_slot)(void *,uintptr_t);
    bool (*dispatch_custom)(void *,const MarvelCookedFrameMessage *);
    bool (*dispatch_string)(void *,const MarvelCookedFrameMessage *);
    bool (*apply_blink)(void *,unsigned type,bool blinking);
} MarvelStockAnimOps;

/* Resolved Play lookup; index -1 is native unresolved name (retains its
 * current resolved clip, following the engine's ordinary Replay branch). */
bool marvel_stock_animator_play(MarvelStockAnimator *,const MarvelStockAnimOps *,
                                 int32_t id,bool keep_frame,float speed);
bool marvel_stock_animator_replay(MarvelStockAnimator *,const MarvelStockAnimOps *,bool reset_reverse);
bool marvel_stock_animator_tick(MarvelStockAnimator *,const MarvelStockAnimOps *,float dt);
#endif
