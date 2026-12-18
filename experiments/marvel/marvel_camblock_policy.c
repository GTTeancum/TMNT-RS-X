#include "marvel_camblock_policy.h"

MarvelRegisteredWaveAction marvel_registered_wave_policy(const LvlWave *row,const SceneObject *o)
{
    if(!row||!o) return MARVEL_REGISTERED_INVARIANT_FAILED;
    if(row->startActive||o->startActive) return MARVEL_REGISTERED_RETAIN_ONLY;
    if(o->active&&o->kind!=OBJ_CUTSCENE) return MARVEL_REGISTERED_INVARIANT_FAILED;
    return MARVEL_REGISTERED_RESET_AND_ACTIVATE;
}

bool marvel_skip_group_reset(const CamBlock *b,int row)
{
    if(!b||!b->data||!b->waves||row<0||row>=b->data->waveCount||
       b->waves[row].group<0) return true;
    for(int i=0;i<b->data->waveCount;++i)
        if(i!=row&&b->waves[i].group==b->waves[row].group) return true;
    return false;
}

bool marvel_keep_group_reset_flags(const CamBlock *b,int row,const SceneObject *o)
{
    if(o->kind==OBJ_BREAKABLE) return o->startActive;
    return b->waves[row].startActive&&!b->disabled[row]&&!b->debugDisabled;
}

int marvel_current_wave_threshold(const LvlWave *row,bool has_next_eligible)
{
    return has_next_eligible?row->enemyThresholdToNextWave:0;
}

bool marvel_camera_activation_due(const LvlCamBlock *data,bool auto_scroll,
                                  bool center_in_activation_area,float path_ratio,
                                  float midpoint_ratio)
{
    return auto_scroll||data->triggerPoint==TRIGGERED_AT_IGNORE_WAYPOINTS||
        center_in_activation_area||path_ratio==midpoint_ratio;
}
