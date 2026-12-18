#ifndef MARVEL_TITLE_PARTICIPANT_PUBLISH_H
#define MARVEL_TITLE_PARTICIPANT_PUBLISH_H

#include "marvel_scene_participants.h"

typedef struct {
    MarvelSceneIdentity controller; /* verified actual input owner, not a pad index */
    uint64_t user;                 /* actual platform account value; may be zero */
} MarvelTitleAcceptedInput;

typedef struct {
    void *ctx;
    bool (*read_actual_accepted_input)(void *, uint32_t same_frame_down, MarvelTitleAcceptedInput *);
    bool (*remove_all_registered_participants)(void *);
    /* Real local manager creation, including checked controller, save,
       identity/id, NetInfo/readiness and save-use effects. No Reset/list/#3 here. */
    bool (*construct_local_participant)(void *, const MarvelTitleAcceptedInput *, MarvelSceneIdentity *);
    bool (*virtual_participant_reset)(void *, MarvelSceneIdentity);
    bool (*append_to_actual_manager_list)(void *, MarvelSceneIdentity);
    bool (*send_player_added_3_synchronously)(void *, MarvelSceneIdentity);
    bool (*set_actual_title_menu_controller)(void *, MarvelSceneIdentity);
} MarvelTitleParticipantOps;

/* Optional title acceptance hook for the matched native branch only. False
   after actual effects is incomplete and does not permit rollback/retry. */
bool marvel_title_accept_local_participant(void *provider, uint32_t same_frame_down);

#endif
