#include "marvel_scene_player_view.h"
#include <string.h>

static bool usable(const MarvelScenePlayerView *v)
{
    return v&&v->selected_marvel_profile&&v->identity&&v->identity->scene&&
           v->seats&&v->seats->count<=MARVEL_SCENE_SEATS;
}

bool marvel_scene_publish_seat_view(Scene *s,const MarvelScenePlayerView *v)
{
    if(!usable(v)||!s||v->identity->scene!=s||!v->read_player_flag||
       v->seats->count>SCENE_MAX_PLAYERS) return false;
    struct Player *players[SCENE_MAX_PLAYERS]={0};
    for(unsigned n=0;n<v->seats->count;++n){
        const MarvelSceneIdentity seat=v->seats->seats[n].participant;
        MarvelSceneIdentity actor;
        SceneObject *body;
        if(!seat||!marvel_scene_representative(v->seats,seat,v->read_player_flag,v->ctx,&actor)||
           !actor||!marvel_scene_identity_resolve(v->identity,actor,&body)||
           !body||body->kind!=OBJ_PLAYER||body->disposed) return false;
        for(unsigned j=0;j<n;++j) if(players[j]==(struct Player *)body) return false;
        players[n]=(struct Player *)body; /* existing Scene.c OBJ_PLAYER layout */
    }
    memcpy(s->players,players,sizeof players);
    s->playerCount=(int)v->seats->count;
    return true;
}

bool marvel_scene_borrow_body(const MarvelScenePlayerView *v,unsigned ordinal,SceneObject **out,
                              MarvelSceneBinding *ownership)
{
    if(!usable(v)||!out||!ownership) return false;
    MarvelSceneBinding binding;
    SceneObject *body;
    if(!marvel_scene_body_at(v->seats,ordinal,&binding)||
       !marvel_scene_identity_resolve(v->identity,binding.actor,&body)||
       !body||body->kind!=OBJ_PLAYER||body->disposed) return false;
    *out=body;
    *ownership=binding;
    return true;
}
