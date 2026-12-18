/* Bounded host-shareable Xbox controller sampling and output copy. */
#ifndef MARVEL_OPENING_XBOX_IO_H
#define MARVEL_OPENING_XBOX_IO_H
#include "opening_scene.h"
#include <string.h>
enum { OPENING_XBOX_W=640, OPENING_XBOX_H=480, OPENING_XBOX_NEUTRAL_TICKS=12 };
#ifndef OPENING_XBOX_NO_PAD
typedef struct OpeningXboxPad {
    unsigned neutral;
    bool armed, was_x;
} OpeningXboxPad;
static int opening_sign(int x){return (x>0)-(x<0);}

/* Digital-only for this runtime. Up is negative world Y. Buttons use SDL's
 * controller mapping; one light request per rising X, never a held heavy.
 * Neutral samples on attach are a guard, not proof of USB first-sample parity. */
static OpeningInput opening_xbox_input(OpeningXboxPad *pad,bool attached,bool x,
                                   int ax,int ay,bool left,bool right,bool up,bool down)
{
    const OpeningInput empty={0};
    if (!attached) {
        *pad=(OpeningXboxPad){0};
        return empty;
    }
    int dx=(ax>16384)-(ax<-16384)+(int)right-(int)left;
    int dy=(ay>16384)-(ay<-16384)+(int)down-(int)up;
    if (!pad->armed) {
        if (x || dx || dy) pad->neutral=0;
        else if (++pad->neutral==OPENING_XBOX_NEUTRAL_TICKS) pad->armed=true;
        return empty;
    }
    bool edge=x&&!pad->was_x;
    pad->was_x=x;
    return (OpeningInput){(int8_t)opening_sign(dx),(int8_t)opening_sign(dy),edge,edge};
}

#endif

/* Called once before game loop; the picture never touches the black border. */
static void opening_xbox_clear(uint32_t *fb)
{
    for (size_t i=0;i<(size_t)OPENING_XBOX_W*OPENING_XBOX_H;++i)
        fb[i]=UINT32_C(0xff000000);
}

static void opening_xbox_copy(uint32_t *fb,const uint32_t *pixels)
{
    enum { X=(OPENING_XBOX_W-OPENING_PAINT_W)/2, Y=(OPENING_XBOX_H-OPENING_PAINT_H)/2 };
    for (size_t y=0;y<OPENING_PAINT_H;++y)
        memcpy(fb+(y+Y)*OPENING_XBOX_W+X,pixels+y*OPENING_PAINT_W,OPENING_PAINT_W*sizeof *fb);
}
#endif
