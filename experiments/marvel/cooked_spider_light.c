#include "cooked_spider_light.h"
#include <math.h>
#include <string.h>

#define TAG(x) "ParisSerializer." #x "ReadWriter"
static bool tag(MarvelCookedReader *r,const char *name)
{
    MarvelCookedBytes b;
    return marvel_cooked_string(r,&b)&&marvel_cooked_string_equals(b,name);
}
static bool named_text(MarvelCookedReader *r,const char *name,MarvelCookedBytes *b)
{
    return tag(r,name)&&marvel_cooked_string(r,b);
}
static bool attack_ref(MarvelCookedReader *r,MarvelCookedAttackReference *a)
{
    return tag(r,TAG(AttackID))&&marvel_cooked_guid(r,&a->indexed)&&marvel_cooked_guid(r,&a->id);
}
static bool same_guid(MarvelCookedGuid a,MarvelCookedGuid b)
{
    return memcmp(a.identity,b.identity,sizeof a.identity)==0;
}
bool marvel_cooked_spider_light_refs(MarvelCookedBytes bytes,MarvelCookedSpiderLightRefs *out)
{
    if (!out) return false;
    MarvelCookedReader r={.bytes=bytes};
    MarvelCookedSpiderLightRefs a={0};
    MarvelCookedAttackReference air_attack,air_throw;
    MarvelCookedBytes text;
    float number;
    bool flag;
    int32_t count;
    if (!tag(&r,TAG(CharacterInfo))||!marvel_cooked_flag(&r,&flag)||
        !marvel_cooked_string(&r,&a.actor_template)||
        !marvel_cooked_string_equals(a.actor_template,"Player\\Spiderman")||
        !attack_ref(&r,&air_attack)||!named_text(&r,TAG(AnimationID),&text)||
        !marvel_cooked_flag(&r,&flag)||!marvel_cooked_string(&r,&text))
        return false;
    /* AirGrabAbortAnim, AirGrabAnim, AirGrabAnticAnim. */
    for (unsigned i=0;i<3;++i) if (!named_text(&r,TAG(AnimationID),&text)) return false;
    /* AirGrabGravityFactor, MinimumAnimationDuration, Recovery. */
    for (unsigned i=0;i<3;++i) if (!marvel_cooked_f32(&r,&number)) return false;
    if (!attack_ref(&r,&air_throw)||!named_text(&r,TAG(SoundID),&text)||
        !named_text(&r,TAG(SoundID),&text)||
        !marvel_cooked_string(&r,&a.animation_path)||
        !marvel_cooked_string_equals(a.animation_path,"Animations\\Players\\Spiderman\\Spiderman")||
        !marvel_cooked_i32(&r,&count)||count!=MARVEL_SPIDER_LIGHT_COUNT)
        return false;
    const MarvelCookedGuid nil={{0}};
    for (size_t i=0;i<MARVEL_SPIDER_LIGHT_COUNT;++i) {
        if (!marvel_cooked_character_attack_ref(&r,&a.light[i])||
            !same_guid(a.light[i].id,a.light[i].indexed)||same_guid(a.light[i].id,nil))
            return false;
        for (size_t j=0;j<i;++j) if (same_guid(a.light[i].id,a.light[j].id)) return false;
    }
    if (!attack_ref(&r,&a.special_finisher_field)||!attack_ref(&r,&a.rising_field)||
        !same_guid(a.special_finisher_field.id,a.special_finisher_field.indexed)||
        !same_guid(a.rising_field.id,a.rising_field.indexed))
        return false;
    a.unparsed_character_tail=(MarvelCookedBytes){r.bytes.data+r.at,r.bytes.size-r.at};
    *out=a;
    return true;
}

static bool known_light(const MarvelCookedAttackRow *r)
{
    if (!r||r->kind!=MARVEL_ATTACK_PLAYER||r->projectile_count||
        r->tail.player.energy<0||r->tail.player.ammo<0||!isfinite(r->damage)||
        !isfinite(r->depth[0])||!isfinite(r->depth[1]))
        return false;
    for (size_t i=0;i<MARVEL_ATTACK_GROUP_COUNT;++i) {
        const MarvelCookedAttackGroup *g=&r->group[i];
        if (g->loop.size||g->recovery.size||g->loop_setting||g->repeat_count||
            (g->start.size!=0)!=(i==MARVEL_ATTACK_NORMAL))
            return false;
    }
    return true;
}
bool marvel_cooked_spider_lights(MarvelCookedBytes hero,MarvelCookedBytes attacks,MarvelCookedSpiderLights *out)
{
    if (!out) return false;
    MarvelCookedSpiderLights local={0};
    if (!marvel_cooked_spider_light_refs(hero,&local.authored)) return false;
    MarvelCookedAttackLookup want[MARVEL_SPIDER_LIGHT_COUNT];
    for (size_t i=0;i<MARVEL_SPIDER_LIGHT_COUNT;++i)
        want[i]=(MarvelCookedAttackLookup){local.authored.light[i].id,MARVEL_ATTACK_PLAYER};
    if (!marvel_cooked_attack_list_find(attacks,want,MARVEL_SPIDER_LIGHT_COUNT,local.exact))
        return false;
    for (size_t i=0;i<MARVEL_SPIDER_LIGHT_COUNT;++i) if (!known_light(&local.exact[i])) return false;
    *out=local;
    return true;
}
const MarvelCookedAttackRow *marvel_cooked_spider_standard_attack(const MarvelCookedSpiderLights *a,int32_t i)
{
    if (!a||i<0||!a->authored.actor_template.data) return NULL;
    const unsigned k=(unsigned)i>=MARVEL_SPIDER_LIGHT_COUNT?MARVEL_SPIDER_LIGHT_COUNT-1u:(unsigned)i;
    return &a->exact[k];
}
