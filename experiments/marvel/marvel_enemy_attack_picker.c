#include "marvel_enemy_attack_picker.h"

MarvelEnemyAttackPickResult marvel_enemy_attack_pick_fresh(
    const MarvelEnemyAttackPickerOps *o,uint8_t category_bits,int32_t reaction,
    bool check_depth,MarvelEnemyAttackChoice *scratch,size_t scratch_count,const void **result)
{
    if(!o||!o->count||!o->consider||!o->rand_inclusive||!result||
       (!scratch&&scratch_count))
        return MARVEL_ENEMY_ATTACK_PICK_UNAVAILABLE;
    size_t count[2]={0,0};
    for(unsigned family=0;family<2;++family)
        if((category_bits&(2u<<family))&&!o->count(o->ctx,family!=0,&count[family]))
            return MARVEL_ENEMY_ATTACK_PICK_UNAVAILABLE;
    if(count[0]>scratch_count||count[1]>scratch_count-count[0])
        return MARVEL_ENEMY_ATTACK_PICK_UNAVAILABLE;

    size_t n=0;
    int64_t sum=0;
    for(unsigned family=0;family<2;++family){
        for(size_t i=0;i<count[family];++i){
            MarvelEnemyAttackChoice choice={0};
            bool valid;
            if(!o->consider(o->ctx,family!=0,i,reaction,check_depth,&valid,&choice))
                return MARVEL_ENEMY_ATTACK_PICK_UNAVAILABLE;
            if(!valid) continue;
            if(!choice.settings) return MARVEL_ENEMY_ATTACK_PICK_UNAVAILABLE;
            sum+=choice.effective_chance;
            if(sum<INT32_MIN||sum>INT32_MAX)
                return MARVEL_ENEMY_ATTACK_PICK_UNAVAILABLE; /* unchecked overflow excluded */
            scratch[n++]=choice;
        }
    }
    if(!n){
        *result=NULL;
        return MARVEL_ENEMY_ATTACK_PICK_EMPTY;
    }

    const int32_t lo=sum<0?(int32_t)sum:0, hi=sum>0?(int32_t)sum:0;
    /* Exclude the managed special Random.Next() overflow/sentinel path;
     * keep the ordinary native inclusive range arithmetic exact. */
    if(hi>=INT32_MAX-1||(int64_t)hi+1-lo>INT32_MAX)
        return MARVEL_ENEMY_ATTACK_PICK_UNAVAILABLE;
    int32_t draw;
    if(!o->rand_inclusive(o->ctx,lo,hi,&draw)||draw<lo||draw>hi)
        return MARVEL_ENEMY_ATTACK_PICK_UNAVAILABLE;
    float bucket=(float)draw;
    for(size_t i=0;i<n;++i){
        const int32_t weight=scratch[i].effective_chance;
        if(weight>0&&bucket<=(float)weight){
            *result=scratch[i].settings;
            return MARVEL_ENEMY_ATTACK_PICK_SELECTED;
        }
        bucket-=(float)weight;
    }
    *result=scratch[n-1].settings;
    return MARVEL_ENEMY_ATTACK_PICK_SELECTED;
}
