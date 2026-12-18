#ifndef OPENING_HUD_RECEIPTS_H
#define OPENING_HUD_RECEIPTS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <limits.h>
#include <math.h>

enum { MhdPlayerBuckets=4, MhdTextSlots=60, MhdMaxActivePerPlayer=128 };
typedef struct { uint8_t r,g,b,a; } MhdColor;
typedef enum { MHD_NOT_IN_SCOPE=-2, MHD_INVALID=-1, MHD_SKIP=0, MHD_ADDED=1 } MhdAdd;
typedef enum { MHD_PLAYER_TO_ENEMY, MHD_ENEMY_TO_PLAYER } MhdNeutralRoute;
typedef struct {
    unsigned message, player_id;
    bool authentic_local_result, exact_victim_receiver, scene_bound;
    bool live_numbers_enabled, hide_value;
    bool effective_crit; /* actual EffectiveDamage.Effectiveness == 1 */
    MhdNeutralRoute route;
    int32_t actual_hp_loss;
    float victim_x,victim_y,victim_z;
} MhdReceipt;
typedef struct {
    float x,y,vx,vy,remaining;
    MhdColor fill,outline,shadow;
    unsigned text_slot;
    bool critical;
} MhdNumber;
typedef struct {
    MhdNumber num[MhdPlayerBuckets][MhdMaxActivePerPlayer];
    unsigned n[MhdPlayerBuckets], next_text;
    int32_t text[MhdTextSlots];
    bool poisoned;
} MhdDamageDisplay;
typedef bool (*MhdSharedWord)(void *,uint32_t *);
typedef struct {
    const char *font_id;
    float center_x,y;
    int32_t text_integer;
    MhdColor fill, outline;
    bool is_drop_shadow;
} MhdTextDraw;
typedef bool (*MhdSubmitText)(void *,const MhdTextDraw *);

static inline void mhd_reset_scene_display(MhdDamageDisplay *s)
{
    if (!s) return;
    for (unsigned i=0;i<MhdPlayerBuckets;++i) s->n[i]=0;
    s->poisoned=false;
}
static inline MhdAdd mhd_add_result33(MhdDamageDisplay *s,const MhdReceipt *r,
    MhdSharedWord next,void *shared)
{
    if (!s||!r||s->poisoned||s->next_text>=MhdTextSlots) return MHD_INVALID;
    if (r->message!=33||!r->authentic_local_result) return MHD_NOT_IN_SCOPE;
    if (!r->exact_victim_receiver||!r->scene_bound||!r->live_numbers_enabled||
        r->hide_value||r->actual_hp_loss<=0||r->player_id>=MhdPlayerBuckets) return MHD_SKIP;
    if (r->route!=MHD_PLAYER_TO_ENEMY&&r->route!=MHD_ENEMY_TO_PLAYER) return MHD_NOT_IN_SCOPE;
    if (!next||!isfinite(r->victim_x)||!isfinite(r->victim_y)||!isfinite(r->victim_z)||
        !isfinite(r->victim_y-(r->victim_z+94.0f))) return MHD_INVALID;
    unsigned player=r->player_id;
    if (s->n[player]>=MhdMaxActivePerPlayer) { s->poisoned=true; return MHD_INVALID; }
    uint32_t raw;
    if (!next(shared,&raw)) { s->poisoned=true; return MHD_INVALID; }
    double u=(double)raw*2.3283064365386962890625e-10;
    MhdColor black={0,0,0,255};
    MhdNumber v={
        .x=r->victim_x,.y=r->victim_y-(r->victim_z+94.0f),
        .vx=(float)(20.0*u-10.0),.vy=-60.0f,.remaining=1.25f*.7f,
        .fill=r->route==MHD_PLAYER_TO_ENEMY ? (MhdColor){255,255,255,255}
                                         : (MhdColor){255,56,56,255},
        .outline=black,.shadow=black,.text_slot=s->next_text,.critical=r->effective_crit
    };
    s->text[s->next_text]=r->actual_hp_loss;
    s->next_text=(s->next_text+1)%MhdTextSlots;
    s->num[player][s->n[player]++]=v;
    return MHD_ADDED;
}
static inline float mhd_brake_to_zero(float v,float a,float dt)
{
    float speed=v+(v<0.0f?a:-a)*dt;
    if ((v<0.0f&&speed>0.0f)||(v>=0.0f&&speed<0.0f)) return 0.0f;
    return speed;
}
/* Caller invokes at real Scene2d ordinary DamageDisplay.Tick, never from
 * draw, player-local freeze, menu pause or Scene2d freeze substitute. */
static inline bool mhd_tick_display(MhdDamageDisplay *s,float dt)
{
    if (!s||s->poisoned||!isfinite(dt)||dt<0.0f) return false;
    for (unsigned player=0;player<MhdPlayerBuckets;++player) {
        for (unsigned n=s->n[player];n>0;--n) {
            unsigned i=n-1;
            MhdNumber *m=&s->num[player][i];
            m->remaining-=dt;
            m->vx=mhd_brake_to_zero(m->vx,10.0f/.7f,dt);
            m->vy=mhd_brake_to_zero(m->vy,100.0f/.7f,dt);
            if (m->vx!=0.0f||m->vy!=0.0f) {
                m->x+=m->vx*dt;
                m->y+=m->vy*dt;
            }
            if (m->remaining<=0.0f) {
                for (unsigned j=i+1;j<s->n[player];++j) s->num[player][j-1]=s->num[player][j];
                --s->n[player]; continue;
            }
            float fade=.30f*.7f;
            if (m->remaining<fade) {
                uint8_t a=(uint8_t)((m->remaining/fade)*255.0f);
                m->fill.a=a; m->outline.a=a; m->shadow.a=a;
            }
        }
    }
    return true;
}
/* Backend must use actual DrawTextAligned align=2 and camera-relative
 * depth-disabled phase, NOT pass coordinates through a second projection. */
static inline bool mhd_draw_damage_bucket(const MhdDamageDisplay *s,unsigned player,
    unsigned cheat_value8,MhdSubmitText text,void *ctx)
{
    if (!s||s->poisoned||player>=MhdPlayerBuckets||!text) return false;
    if (cheat_value8>=2) return true;
    for (unsigned i=0;i<s->n[player];++i) {
        const MhdNumber *r=&s->num[player][i];
        const char *font=r->critical ? "Groundhog" : "NutshellNews";
        int32_t damage=s->text[r->text_slot];
        MhdTextDraw d={font,r->x,r->y+2,damage,r->shadow,{0,0,0,0},true};
        if (!text(ctx,&d)) return false;
        d=(MhdTextDraw){font,r->x,r->y,damage,r->fill,r->outline,false};
        if (!text(ctx,&d)) return false;
    }
    return true;
}

typedef struct { bool visible; float blink_elapsed; } MhdComboWidget;
typedef struct { bool set_value; float value; bool visible; } MhdComboCmd;
/* Called only by live, bound StateReady mode2 HUD. Initialize widget with
 * its authored/actual visibility, not a synthetic phase at spawn. */
static inline bool mhd_combo_tick(MhdComboWidget *w,int32_t actual_points,
    float actual_expiry_remaining,float hud_dt,MhdComboCmd *out)
{
    if (!w||!out||!isfinite(actual_expiry_remaining)||!isfinite(hud_dt)||hud_dt<0.0f||
        !isfinite(w->blink_elapsed+hud_dt)) return false;
    if (actual_points<=0) w->visible=false;
    else if (10.0f-actual_expiry_remaining>5.0f) {
        w->blink_elapsed+=hud_dt;
        if (w->blink_elapsed>.20f) {
            w->blink_elapsed-=.20f;
            w->visible=!w->visible;
        }
    } else w->visible=true;
    *out=(MhdComboCmd){actual_points>0,(float)actual_points,w->visible};
    return true;
}

typedef struct { uintptr_t hero_id; int32_t hp,max_hp,hp_to_recover; } MhdHeroInfo;
typedef struct {
    bool update_primary,resize_primary,primary_immediate,primary_recovery_immediate;
    int32_t new_primary_width;
    float primary,primary_recovery;
    bool update_secondary,secondary_immediate,secondary_recovery_immediate;
    float secondary,secondary_recovery;
} MhdHealthCmd;
/* Data-command adapter only. GaugeBar easing, region transforms and layer
 * colors belong to actual authored widget handles. All supplied values are
 * committed gameplay/state data, never receipt damage or computed from art. */
static inline bool mhd_health_cmd(const MhdHeroInfo *primary,const MhdHeroInfo *secondary,
    uintptr_t last_bound_hero,int32_t authored_primary_width,
    int32_t start_max_hp,int32_t health_skill_count,MhdHealthCmd *out)
{
    if (!out) return false;
    MhdHealthCmd c={0};
    if (primary) {
        if (!primary->hero_id||primary->max_hp<=0) return false;
        c.update_primary=true;
        c.primary=(float)primary->hp/(float)primary->max_hp;
        c.primary_recovery_immediate=true;
        if (primary->hero_id!=last_bound_hero) {
            int64_t denom=(int64_t)start_max_hp+health_skill_count;
            if (denom<=0||denom>INT32_MAX||authored_primary_width<0) return false;
            float factor=(float)primary->max_hp/(float)denom;
            float width=(float)authored_primary_width*factor;
            if (!isfinite(width)||(double)width>(double)INT32_MAX) return false;
            c.resize_primary=true; c.primary_immediate=true;
            c.new_primary_width=(int32_t)width;
            c.primary_recovery=c.primary;
        } else c.primary_recovery=(float)primary->hp_to_recover/(float)primary->max_hp;
    }
    if (secondary) {
        if (!secondary->hero_id||secondary->max_hp<=0) return false;
        c.update_secondary=true;
        c.secondary=(float)secondary->hp/(float)secondary->max_hp;
        c.secondary_recovery=(float)secondary->hp_to_recover/(float)secondary->max_hp;
        c.secondary_immediate=true; c.secondary_recovery_immediate=false;
    }
    *out=c; return true;
}
#endif
