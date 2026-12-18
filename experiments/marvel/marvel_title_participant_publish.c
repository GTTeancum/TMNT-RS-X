#include "marvel_title_participant_publish.h"

bool marvel_title_accept_local_participant(void *provider, uint32_t same_frame_down)
{
    const MarvelTitleParticipantOps *ops = provider;
    if (!ops || !same_frame_down || !ops->read_actual_accepted_input ||
        !ops->remove_all_registered_participants || !ops->construct_local_participant ||
        !ops->virtual_participant_reset || !ops->append_to_actual_manager_list ||
        !ops->send_player_added_3_synchronously || !ops->set_actual_title_menu_controller)
        return false;

    MarvelTitleAcceptedInput input = {0};
    void *ctx = ops->ctx;
    if (!ops->read_actual_accepted_input(ctx, same_frame_down, &input) || !input.controller ||
        !ops->remove_all_registered_participants(ctx))
        return false;

    MarvelSceneIdentity participant = 0;
    return ops->construct_local_participant(ctx, &input, &participant) && participant &&
           ops->virtual_participant_reset(ctx, participant) &&
           ops->append_to_actual_manager_list(ctx, participant) &&
           ops->send_player_added_3_synchronously(ctx, participant) &&
           ops->set_actual_title_menu_controller(ctx, participant);
}
