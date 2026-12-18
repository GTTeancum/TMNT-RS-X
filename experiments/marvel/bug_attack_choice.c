#include "bug_attack_choice.h"
#include <math.h>

static float delay_draw(MarvelGameRng *rng,float lower,float upper)
{
    /* The engine's float overload converts NextDouble before the
     * multiply, then adds the lower bound in float. */
    const volatile float scaled=(float)marvel_game_rng_sample(rng)*(upper-lower);
    return scaled+lower;
}

MarvelBugChoiceResult marvel_bug_try_choose(MarvelGameRng *rng,MarvelBugChooser *s,
                                           MarvelBugChoiceInput a)
{
    if (!rng || !s || !a.matches_opening_melee_profile ||
        !isfinite(s->next_check) || rng->next>624)
        return MARVEL_BUG_CHOICE_UNSUPPORTED;
    /* Timer/target early returns do not clear previously selected choice. */
    if (s->next_check>0.0f || !a.has_target)
        return MARVEL_BUG_CHOICE_WAIT;
    if (!isfinite(a.self_hp_ratio) || !isfinite(a.self_z) ||
        !isfinite(a.target_z) || !isfinite(a.flight_floor_offset) ||
        a.flight_floor_offset<=0)
        return MARVEL_BUG_CHOICE_UNSUPPORTED;
    for (unsigned i=0;i<3;++i)
        if (!isfinite(a.entry_cooldown[i]))
            return MARVEL_BUG_CHOICE_UNSUPPORTED;

    const float dz=a.target_z-a.self_z,thresh=a.flight_floor_offset*0.5f;
    if (!isfinite(dz))
        return MARVEL_BUG_CHOICE_UNSUPPORTED;
    /* Setup populates three melee items, and no ranged list. Thus selecting
     * a range category cannot consume a ranged-choice draw for these foes.
     * IsGoodForTarget still applies direction by relative Z and the
     * authored inclusive HP range. Grab/ranged/priority gates do not apply. */
    const bool above=dz>thresh, below=dz< -thresh;
    const bool dir_ok[3]={!above&&!below,!above&&!below,above};
    const int32_t base[3]={95,5,100};
    const MarvelBugChoice authored[3]={MARVEL_BUG_ATTACK1,MARVEL_BUG_ATTACK_COMBO,
                                      MARVEL_BUG_ATTACK_JUMP};
    MarvelBugChoice ordered[3];
    int32_t weight[3];
    size_t n=0,chosen;
    if (a.self_hp_ratio>=0.0f && a.self_hp_ratio<=1.0f) {
        for (unsigned i=0;i<3;++i)
            if (a.entry_cooldown[i]<=0.0f && dir_ok[i]) {
                ordered[n]=authored[i];
                weight[n++]=base[i];
            }
    }
    if (!n) {
        s->selected=MARVEL_BUG_NO_ATTACK;
        s->next_check=delay_draw(rng,0.10f,0.30f);
        return MARVEL_BUG_CHOICE_NONE;
    }
    if (!marvel_game_rng_attack(rng,weight,n,&chosen))
        return MARVEL_BUG_CHOICE_UNSUPPORTED;
    s->selected=ordered[chosen];
    s->next_check=delay_draw(rng,0.5f,1.5f);
    return MARVEL_BUG_CHOICE_FOUND;
}
