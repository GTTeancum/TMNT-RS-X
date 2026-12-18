#include "player_stock_pad.h"
#include <math.h>

static float square_length(float x,float y)
{
    const volatile float xx=x*x,yy=y*y;
    return xx+yy;
}

static void sdk_fna_left_stick(int16_t rx,int16_t ry,float *x,float *y)
{
    /* SDL2_FNAPlatform divides X and Y by opposite signed divisors.
     * Don't saturate -32768 here: circular normalization is later. */
    float sx=(float)rx/32767.0f;
    float sy=(float)ry/-32767.0f;
    const float radius=(float)sqrt((double)square_length(sx,sy));
    const float dead_zone=0.239532470703125f;
    if (radius<=dead_zone) {
        *x=0.0f; *y=0.0f;
        return;
    }
    const volatile float scaled_radius=(radius-dead_zone)/(1.0f-dead_zone);
    const float remap=scaled_radius/radius;
    sx*=remap;
    sy*=remap;
    const float sum=square_length(sx,sy);
    if (sum>1.0f) {
        const float inv=1.0f/(float)sqrt((double)sum);
        sx*=inv; sy*=inv;
    }
    *x=sx; *y=sy;
}

static float abs_action(float direction,unsigned disabled,unsigned bit)
{
    /* Default movement mappings have Smooth=false and a .5
     * component threshold. Equality is not past the deadzone. */
    if (direction<=0.5f || (disabled&bit))
        return 0.0f;
    return fminf(direction,1.0f);
}

bool marvel_player_stock_pad_actions(MarvelStockPad a,MarvelStockPadActions *r)
{
    if (!r || !a.original_local_mapping ||
        ((a.suppressed_analog|a.suppressed_digital)&~15u))
        return false;
    float x,y;
    sdk_fna_left_stick(a.sdl_left_x,a.sdl_left_y,&x,&y);
    const unsigned u=1,d=2,l=4,right=8;
    r->analog=(MarvelMovementBinding){
        .present=true,.resolved_valid=true,.digital_action_type=false,
        .right=abs_action(x,a.suppressed_analog,right),
        .left=abs_action(-x,a.suppressed_analog,l),
        .up=abs_action(y,a.suppressed_analog,u),
        .down=abs_action(-y,a.suppressed_analog,d)
    };
    r->digital=(MarvelMovementBinding){
        .present=true,.resolved_valid=true,.digital_action_type=true,
        .right=a.dpad_right&&!(a.suppressed_digital&right)?1.0f:0.0f,
        .left=a.dpad_left&&!(a.suppressed_digital&l)?1.0f:0.0f,
        .up=a.dpad_up&&!(a.suppressed_digital&u)?1.0f:0.0f,
        .down=a.dpad_down&&!(a.suppressed_digital&d)?1.0f:0.0f
    };
    return true;
}
