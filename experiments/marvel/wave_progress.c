/* Wave-local blocker count and cursor advancement. The caller owns actor
 * state, group membership, intro consumption and the camera transition. */
#include "wave_rules.c"
#include "wave_clock.c"

typedef struct MarvelWaveMember {
    bool wave_object, active, can_block_when_inactive, blocking_completion;
} MarvelWaveMember;

typedef struct MarvelNormalWave {
    MarvelWaveRule admit;
    int threshold;
    float delay;
} MarvelNormalWave;

enum MarvelNormalAdvance { MARVEL_NORMAL_WAIT, MARVEL_NORMAL_NEXT, MARVEL_NORMAL_DONE };

bool marvel_enemy_blocks_wave(bool active_in_wave, bool has_blocking_spawner)
{
    return active_in_wave || has_blocking_spawner;
}

enum MarvelNormalAdvance marvel_normal_wave_tick(const MarvelNormalWave *waves, size_t n,
        size_t index, enum MarvelWaveTier tier, float *timer, float dt,
        bool authority, bool manual, bool camera_owns_block, bool force_delay,
        const MarvelWaveMember *members, size_t member_count, size_t *next)
{
    if (!waves || index>=n || n>4096 || !timer || !next || member_count>4096 ||
        (!members && member_count))
        return MARVEL_NORMAL_WAIT;
    *next=index;
    int blockers=0;
    for (size_t j=0;j<member_count;++j) {
        const MarvelWaveMember m=members[j];
        blockers += m.wave_object && (m.active || m.can_block_when_inactive) &&
                    m.blocking_completion;
    }
    size_t i=index+1;
    for (;i<n;++i)
        if (marvel_find_wave(&waves[i].admit,1,0,tier)==0)
            break;
    MarvelActiveWave w={true,i<n,force_delay,blockers,waves[index].threshold,waves[index].delay};
    if (!marvel_active_tick(timer,dt,authority,manual,camera_owns_block,w))
        return MARVEL_NORMAL_WAIT;
    *next=i;
    return i<n ? MARVEL_NORMAL_NEXT : MARVEL_NORMAL_DONE;
}

#ifdef MARVEL_WAVE_PROGRESS_TEST
#include <stdio.h>
#include <stdlib.h>
#define VERIFY(x) do { if (!(x)) { fprintf(stderr,"Wave progress failed at %d\n",__LINE__); return EXIT_FAILURE; } } while(0)
int main(void)
{
    const MarvelNormalWave waves[]={{{1,false,false},0,2.5f},
                                    {{6,false,false},0,1.5f},
                                    {{1,false,false},2,0}};
    MarvelWaveMember m={true,true,false,true};
    float t=2.5f;
    size_t next;
    VERIFY(marvel_normal_wave_tick(waves,3,0,MARVEL_WAVE_SOLO,&t,.25f,true,false,true,false,&m,1,&next)==MARVEL_NORMAL_WAIT);
    VERIFY(t==2.25f && next==0);
    m.blocking_completion=marvel_enemy_blocks_wave(false,false);
    VERIFY(marvel_normal_wave_tick(waves,3,0,MARVEL_WAVE_SOLO,&t,.25f,true,false,false,false,&m,1,&next)==MARVEL_NORMAL_WAIT);
    VERIFY(t==2.0f && next==0);
    VERIFY(marvel_normal_wave_tick(waves,3,0,MARVEL_WAVE_SOLO,&t,.25f,true,false,true,false,&m,1,&next)==MARVEL_NORMAL_NEXT);
    VERIFY(t==1.75f && next==2);
    t=0;m.blocking_completion=marvel_enemy_blocks_wave(false,true);m.active=false;m.can_block_when_inactive=true;
    VERIFY(marvel_normal_wave_tick(waves,3,2,MARVEL_WAVE_SOLO,&t,.25f,true,false,true,false,&m,1,&next)==MARVEL_NORMAL_WAIT);
    m.can_block_when_inactive=false;
    VERIFY(marvel_normal_wave_tick(waves,3,2,MARVEL_WAVE_SOLO,&t,.25f,true,false,true,false,&m,1,&next)==MARVEL_NORMAL_DONE);
    VERIFY(next==3);
    puts("PASS: active/KO blocker counting, camera ownership, tier skip, and final exhaustion.");
    return EXIT_SUCCESS;
}
#endif
