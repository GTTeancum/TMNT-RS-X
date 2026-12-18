#include "marvel_mission_result_publish.h"

#include <stddef.h>

MarvelMissionResultPublishStatus marvel_publish_confirmed_mission_result(MarvelMissionResultRoute route,
    struct Scene *scene,bool mission_clear,const MarvelMissionResultPublishOps *ops)
{
    if(route==MARVEL_MISSION_RESULT_NOT_SELECTED) return MARVEL_MISSION_PUBLISH_NOT_SELECTED;
    if(route!=MARVEL_MISSION_RESULT_LOCAL) return MARVEL_MISSION_PUBLISH_UNSUPPORTED_ROUTE;
    if(!scene||!ops||!ops->create_owned_snapshot||!ops->set_mission_clear||!ops->publish_level_result)
        return MARVEL_MISSION_PUBLISH_INVALID;
    if(ops->base_before_result&&!ops->base_before_result(ops->ctx,scene,mission_clear))
        return MARVEL_MISSION_PUBLISH_BASE_ERROR;
    MarvelMissionResultSnapshot *result=NULL;
    if(!ops->create_owned_snapshot(ops->ctx,scene,&result)||!result)
        return MARVEL_MISSION_PUBLISH_SNAPSHOT_ERROR;
    if(!ops->set_mission_clear(ops->ctx,result,mission_clear))
        return MARVEL_MISSION_PUBLISH_WRITE_ERROR;
    if(!ops->publish_level_result(ops->ctx,scene,result))
        return MARVEL_MISSION_PUBLISH_DISPATCH_ERROR;
    return MARVEL_MISSION_PUBLISH_OK;
}
