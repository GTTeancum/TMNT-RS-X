#include "marvel_message_boundary.h"
#include "scene.h"

#define E(id,meaning) case id: *out=(MarvelMessageRoute){MARVEL_MESSAGE_##meaning,MARVEL_MESSAGE_NATIVE_EMPTY,MSG_##meaning}; return true
#define T(id,meaning,native) case id: *out=(MarvelMessageRoute){MARVEL_MESSAGE_##meaning,MARVEL_MESSAGE_NATIVE_TYPED,MSG_##native}; return true
#define P(id,meaning) case id: *out=(MarvelMessageRoute){MARVEL_MESSAGE_##meaning,MARVEL_MESSAGE_PRODUCT_ONLY,-1}; return true
#define N(id,meaning) case id: *out=(MarvelMessageRoute){MARVEL_MESSAGE_##meaning,MARVEL_MESSAGE_REMOTE_UNSUPPORTED,-1}; return true

bool marvel_message_boundary(MarvelMessageDomain domain,uint8_t id,MarvelMessageRoute *out)
{
    if(!out) return false;
    switch(domain){
    case MARVEL_WIRE_ENGINE:
        switch(id){
        T(11,TRIGGER,TRIGGER);
        T(15,CUTSCENE_LOCK,CUTSCENE_LOCK);
        T(16,CUTSCENE_UNLOCK,CUTSCENE_UNLOCK);
        T(17,SEAT_SPAWNED,PLAYER_SPAWNED);
        T(21,START_TRIGGERED_FADE,CAMBLOCK_ACTIVE_START);
        T(22,STOP_TRIGGERED_FADE,CAMBLOCK_ACTIVE_END);
        default: return false;
        }
    case MARVEL_WIRE_LOCAL_GAME:
        switch(id){
        T(33,ATTACK_RESULT,ATTACK_RESULT);
        T(35,WAVE_INIT,WAVE_RESET);
        E(36,WAVE_START);
        P(37,WAVE_END);
        P(38,PLAYER_ATTACK_STARTED);
        P(45,CHALLENGE_UPDATE);
        P(46,BREAKABLE_DEAD);
        P(47,DRONE_DETECTED);
        P(48,BREAKABLE_RELEASE);
        default: return false;
        }
    case MARVEL_WIRE_NETWORK_BASE:
        switch(id){
        P(32,ROOM_EXIT); /* valid local event; packet forwarding separate */
        default: return false;
        }
    case MARVEL_WIRE_NETWORK_GAME:
        switch(id){
        N(54,NETWORK_DAMAGE);
        P(82,MISSION_RESULT);
        P(83,PLAYER_END_BOSS);
        P(85,TEAM_READY);
        P(86,TEAM_ROSTER);
        P(87,TEAM_CANCEL);
        P(88,TEAM_EXECUTE_REQUEST);
        P(89,TEAM_EXECUTE);
        P(113,TOSSED_IN_PIT);
        default: return false;
        }
    default: return false;
    }
}
#undef N
#undef P
#undef T
#undef E

bool marvel_message_damage_result(int32_t result)
{
    /* Managed AttackResult.DidDamage accepts Hit, and the actual
     * AttackResultEx override adds exactly Knockdown and Armored. */
    return result==0||result==2||result==3;
}
