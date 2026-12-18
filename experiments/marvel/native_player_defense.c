#include "native_player_defense.h"
#include <math.h>

static int sign(float f) {return (f>0.0f)-(f<0.0f);}
static bool call(MarvelDefense *d,MarvelDefenseEvent e,int arg,uintptr_t id,float dt)
{
    return d->ops.event(d->ops.ctx,e,arg,id,dt);
}
static void event(MarvelDefense *d,MarvelDefenseEvent e){(void)call(d,e,0,0,0.0f);}
static void play(MarvelDefense *d,MarvelDefenseClip clip){(void)call(d,MARVEL_DEF_EVENT_CLIP,clip,0,0.0f);}
static void phase(MarvelDefense *d,MarvelDefenseState s)
{
    (void)call(d,MARVEL_DEF_EVENT_STATE,s,0,0.0f);
    d->state=s;
}
bool marvel_defense_init(MarvelDefense *d,MarvelDefenseConfig c,MarvelDefenseOps ops)
{
    if(!d||!ops.event||!ops.try_consume||!ops.freeze||!c.is_ordinary_local_profile||
       !isfinite(c.dodge_speed)||!isfinite(c.dodge_accel)||!isfinite(c.dodge_decel)||
       !isfinite(c.perfect_window)||!isfinite(c.parry_window)||!isfinite(c.parry_range)||
       !isfinite(c.parry_shove)||!isfinite(c.parry_decel)||c.parry_attack_count>32767u)
       return false;
    *d=(MarvelDefense){.cfg=c,.ops=ops};
    return true;
}
bool marvel_defense_should_begin(MarvelDefenseFrame f,float swap,float *ttl)
{
    if(!f.attack.authority||f.attack.ko||f.attack.room_exit||!f.attack.has_control||
       !f.grounded||f.grab_target||f.in_grab||f.in_rising_attack) return false;
    if(swap>0.0f) return true;
    if(ttl&&*ttl>0.0f) {*ttl=0.0f;return true;}
    return false;
}
bool marvel_defense_is_perfect(MarvelDefense *d,MarvelDefenseFrame f,float swap,float *ttl)
{
    return d&&(d->state==MARVEL_DEFENSE_DODGE?d->dodge_elapsed<=d->cfg.perfect_window:
        marvel_defense_should_begin(f,swap,ttl));
}
bool marvel_defense_is_successful_parry(MarvelDefense *d,MarvelDefenseFrame f,float swap,float *ttl)
{
    if(!d)return false;
    if(d->block_elapsed<=d->cfg.parry_window)return true;
    return d->state!=MARVEL_DEFENSE_BLOCK&&marvel_defense_should_begin(f,swap,ttl);
}
static void stop_ground(MarvelSoloBody *b,MarvelDefenseFrame f)
{
    if(f.flying) {
        b->acceleration=(MarvelRingPoint){f.walk_accel,f.walk_accel,0.0f};
        b->speed.z=0.0f;
        b->max_speed=(MarvelRingPoint){0};
    } else {
        b->speed=(MarvelRingPoint){0};
        b->acceleration=(MarvelRingPoint){0.0f,0.0f,f.gravity_accel};
        b->max_speed=(MarvelRingPoint){0.0f,0.0f,f.gravity_cap};
    }
}
bool marvel_defense_begin(MarvelDefense *d,MarvelSoloBody *b,MarvelDefenseFrame f)
{
    if(!d||!b||!f.attack.authority||(f.horizontal_value!=-1&&f.horizontal_value!=1))return false;
    if(d->cfg.defense_kind==0u) {
        const int expected=f.turning_around?-f.horizontal_value:f.horizontal_value;
        const float len2=f.direction_x*f.direction_x+f.direction_y*f.direction_y;
        if(len2>0.0f&&fabsf(f.direction_x)>=fabsf(f.direction_y)&&sign(f.direction_x)==expected) {
            event(d,MARVEL_DEF_EVENT_FLIP);
            f.horizontal_value=-f.horizontal_value;
        }
        phase(d,MARVEL_DEFENSE_DODGE);
        d->move_landed=false;d->tackle_requested=false;d->dodge_elapsed=0.0f;
        b->speed=(MarvelRingPoint){0};
        b->acceleration=(MarvelRingPoint){d->cfg.dodge_accel,0.0f,f.flying?0.0f:f.gravity_accel};
        b->max_speed=(MarvelRingPoint){d->cfg.dodge_speed*(float)-f.horizontal_value,
                                     0.0f,f.flying?0.0f:f.gravity_cap};
        play(d,MARVEL_DEFENSE_DODGE_CLIP);
        event(d,MARVEL_DEF_EVENT_COUNT_DODGE);
        event(d,MARVEL_DEF_EVENT_CLEAR_HOMING);
    } else {
        phase(d,MARVEL_DEFENSE_BLOCK);
        stop_ground(b,f);
        play(d,MARVEL_DEFENSE_BLOCK_START);
        d->block_elapsed=0.0f;
    }
    return true;
}
void marvel_defense_anim_landed(MarvelDefense *d,MarvelSoloBody *b)
{
    if(!d||!b)return;
    d->move_landed=true;
    b->max_speed.x=0.0f;
    if(d->state==MARVEL_DEFENSE_DODGE)b->acceleration.x=d->cfg.dodge_decel;
}
static void request_state(MarvelDefense *d,int s)
{
    (void)call(d,MARVEL_DEF_EVENT_STATE,s,0,0.0f);
    d->state=MARVEL_DEFENSE_NONE;
}
static bool selected(MarvelDefense *d,MarvelDefenseFrame f,MarvelDefenseResolvedAttack a)
{
    return marvel_player_try_start_attack(f.attack,a.authored,a.energy_cost,false,d->ops.try_consume,d->ops.ctx);
}
static bool enter_parry(MarvelDefense *d,MarvelSoloBody *b,MarvelDefenseFrame f)
{
    phase(d,MARVEL_DEFENSE_PARRY);
    if(!d->ops.read_live_parry_frame||!d->ops.read_live_parry_frame(d->ops.ctx,&f))return false;
    if(f.attack.authority&&!f.flying)stop_ground(b,f);
    bool has_attack=f.current_attack_exists;
    if(d->attack_step<d->cfg.parry_attack_count) {
        MarvelDefenseResolvedAttack a;
        if(!d->ops.resolve_parry_attack||!d->ops.resolve_parry_attack(d->ops.ctx,d->attack_step,&a)||!a.authored)
            return false;
        (void)call(d,MARVEL_DEF_EVENT_SET_CURRENT_ATTACK,0,a.identity,0.0f);
        has_attack=true;
    } else play(d,MARVEL_DEFENSE_PARRY_CLIP);
    if(!d->ops.enemy_count||!d->ops.enemy_at||!d->ops.start_stagger||!d->ops.parry_push)return false;
    const size_t n=d->ops.enemy_count(d->ops.ctx);
    for(size_t i=0;i<n;i++) {
        MarvelDefenseEnemyProbe e;
        if(!d->ops.enemy_at(d->ops.ctx,i,&e))return false;
        if(!e.active||e.dead||!e.visible||!e.can_hurt||!e.entered_combat)continue;
        const float x=e.p.x-b->p.x,y=e.p.y-b->p.y,z=e.p.z-b->p.z;
        const float q=(float)sqrt((double)((x*x+y*y)+z*z));
        if(!(q<=d->cfg.parry_range)||!d->ops.start_stagger(d->ops.ctx,e.actor)) continue;
        const float m=x!=0.0f||y!=0.0f?1.0f/(float)sqrt((double)(x*x+y*y)):0.0f;
        const MarvelRingPoint unit={x*m,y*m,0.0f};
        d->ops.parry_push(d->ops.ctx,e.actor,unit,d->cfg.parry_shove,d->cfg.parry_decel);
    }
    if(d->attack_step==0u||!d->cfg.parry_attack_count)event(d,MARVEL_DEF_EVENT_PARRY_ENGAGE_SOUND);
    if(has_attack)(void)call(d,MARVEL_DEF_EVENT_BASE_ATTACK,0,0,0.0f);
    return true;
}
bool marvel_defense_tick(MarvelDefense *d,MarvelSoloBody *b,MarvelDefenseFrame f,float dt,
                         float *local,float swap,float *attack)
{
    if(!d||!b||!isfinite(dt)||dt<0.0f) return false;
    switch(d->state) {
    case MARVEL_DEFENSE_DODGE:
        if(!local||!attack) return false;
        *local-=dt;d->dodge_elapsed+=dt;
        event(d,MARVEL_DEF_EVENT_SPRINT_SAMPLE);
        (void)call(d,MARVEL_DEF_EVENT_SPRINT_UPDATE,f.direction_present,0,dt);
        if(!f.grounded){request_state(d,9);return true;}
        if(call(d,MARVEL_DEF_EVENT_SHOULD_JUMP,0,0,0.0f)){request_state(d,8);return true;}
        if(!d->tackle_requested&&marvel_player_should_attack(f.attack,swap,attack)&&
           selected(d,f,d->cfg.tackle))d->tackle_requested=true;
        if(d->move_landed&&d->tackle_requested) {
            bool right=f.horizontal_value>0;
            if(f.direction_x!=0.0f&&(f.direction_x>0.0f)!=right) {
                event(d,MARVEL_DEF_EVENT_FLIP);right=!right;
            }
            b->speed.x=right?f.run_speed:-f.run_speed;
            b->max_speed=b->speed; /* source copies Speed into cap via WithX(Speed,Speed.X) */
            request_state(d,17);
        } else if(f.animator_finished&&!call(d,MARVEL_DEF_EVENT_CHECK_SPRINT,f.direction_present,0,0.0f))
            (void)call(d,MARVEL_DEF_EVENT_SELECT_MOVEMENT,1,0,dt);
        return true;
    case MARVEL_DEFENSE_BLOCK:
        d->block_elapsed+=dt;
        if(f.animator_finished&&f.clip==MARVEL_DEFENSE_BLOCK_START)play(d,MARVEL_DEFENSE_BLOCK_LOOP);
        if(!f.grounded){request_state(d,9);return true;}
        if(f.attack.authority&&(!f.attack.has_control||!f.defense_level)&&
           (f.active_hero_object||d->block_elapsed>1.0f))request_state(d,5);
        return true;
    case MARVEL_DEFENSE_PARRY:
        if(!attack)return false;
        if(f.current_attack_exists) {
            (void)call(d,MARVEL_DEF_EVENT_BASE_ATTACK,1,0,dt);
            if(!d->ops.read_live_parry_frame||!d->ops.read_live_parry_frame(d->ops.ctx,&f))return false;
        }
        if(d->ops.freeze->timer>0.0f)return true;
        if(d->attack_step+1u<d->cfg.parry_attack_count&&
           (!f.current_attack_exists||f.current_attack_phase==3u||
            (f.current_attack_cancelable&&f.current_attack_phase==2u))&&
           marvel_player_should_attack(f.attack,swap,attack)) {
            MarvelDefenseResolvedAttack a;
            if(!d->ops.resolve_parry_attack||
               !d->ops.resolve_parry_attack(d->ops.ctx,d->attack_step+1u,&a))return false;
            if(selected(d,f,a)) {
                ++d->attack_step;
                return enter_parry(d,b,f);
            }
        }
        if(call(d,MARVEL_DEF_EVENT_CHECK_POWER,0,0,0.0f)||
           call(d,MARVEL_DEF_EVENT_CHECK_SPECIAL,0,0,0.0f))return true;
        if(!f.current_attack_exists||!d->cfg.parry_attack_count) {
            if(!f.grounded)request_state(d,9);
            else if(f.animator_finished)request_state(d,5);
        }
        return true;
    default:return true;
    }
}
void marvel_defense_post_tick(MarvelDefense *d,float dt,MarvelDefenseFrame f)
{
    if(!d)return;
    if(d->state==MARVEL_DEFENSE_DODGE)event(d,MARVEL_DEF_EVENT_PIT_GUARD);
    if(d->state==MARVEL_DEFENSE_PARRY&&f.current_attack_exists)
        (void)call(d,MARVEL_DEF_EVENT_BASE_ATTACK,2,0,dt);
}
void marvel_defense_exit(MarvelDefense *d,float dt,MarvelDefenseFrame f)
{
    if(!d)return;
    if(d->state==MARVEL_DEFENSE_PARRY&&f.current_attack_exists)
        (void)call(d,MARVEL_DEF_EVENT_BASE_ATTACK,4,0,dt);
    d->state=MARVEL_DEFENSE_NONE;
}
bool marvel_defense_filter(const MarvelDefense *d,bool extended,int *ids,size_t n,
                            MarvelShieldContactRead r,void *ctx,bool *dodged)
{
    return d&&marvel_stock_filter_defender_contacts(extended,d->cfg.shield_setup,ids,n,r,ctx,dodged);
}
MarvelDefenseContactResult marvel_defense_contact(MarvelDefense *d,MarvelDefenseFrame f,
    MarvelStockShieldContact a,float *ttl,float swap,bool parry,bool block,
    bool success_block,bool auto_block,bool breaker,bool shield_type)
{
    if(!d)return MARVEL_DEFENSE_CONTACT_NONE;
    MarvelStockShieldContact p=a;
    /* Parry is actual BoxType2 only, not body-shield; Projectile does NOT
     * get the projectile velocity shortcut of WasHitInValidShieldBox. */
    p.has_body_shield=false;p.owner_is_projectile=false;
    if(parry&&p.has_box_record&&p.actual_box_type==2u&&marvel_stock_valid_shield(p)&&
       marvel_defense_is_successful_parry(d,f,swap,ttl))return MARVEL_DEFENSE_CONTACT_PARRY;
    if(!marvel_stock_valid_shield(a))return MARVEL_DEFENSE_CONTACT_NONE;
    if(block&&success_block)return MARVEL_DEFENSE_CONTACT_BLOCK;
    const MarvelStockShieldAction s=marvel_stock_shield_result(false,block,auto_block,breaker,shield_type);
    if(s==MARVEL_SHIELD_CONSUME_AND_BLOCK)return MARVEL_DEFENSE_CONTACT_BLOCK;
    if(s==MARVEL_SHIELD_PASS_THROUGH)return MARVEL_DEFENSE_CONTACT_SHIELD_PASS;
    return MARVEL_DEFENSE_CONTACT_NONE;
}
bool marvel_defense_on_parry(MarvelDefense *d,MarvelSoloBody *b,MarvelDefenseFrame f,uintptr_t enemy)
{
    if(!d||!b)return false;
    (void)call(d,MARVEL_DEF_EVENT_PARRY_CONTACT_AUDIO_SHAKE,f.visible_on_screen,0,0.0f);
    if(enemy)(void)call(d,MARVEL_DEF_EVENT_SET_SWAP_TARGET,0,enemy,0.0f);
    if(f.attack.authority) {
        d->attack_step=0u;
        return enter_parry(d,b,f);
    }
    return true;
}
void marvel_defense_on_block(MarvelDefense *d,uintptr_t attacker)
{
    if(d)(void)call(d,MARVEL_DEF_EVENT_BLOCK_CONTACT_SHOVE,0,attacker,0.0f);
}
void marvel_defense_on_dodge(MarvelDefense *d,MarvelDefenseFrame f,float swap,float *ttl,
                             bool passive,bool projectile,bool convert)
{
    if(!d||!d->cfg.spider_passive||!marvel_defense_is_perfect(d,f,swap,ttl)||
       !passive||(!convert&&projectile))return;
    event(d,MARVEL_DEF_EVENT_SET_AMMO_MAX);
    event(d,MARVEL_DEF_EVENT_PASSIVE_MESSAGE_42);
    event(d,MARVEL_DEF_EVENT_PLAY_INSTANT_PASSIVE);
}
