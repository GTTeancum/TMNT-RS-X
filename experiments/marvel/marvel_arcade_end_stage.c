#include "marvel_arcade_end_stage.h"

MarvelArcadeEndResult marvel_arcade_end_stage(const MarvelArcadeEndStageOps *o)
{
    MarvelArcadeEndContext context = MARVEL_ARCADE_END_CHARACTER_SELECT;
    bool arcade, has_stage, last;
    uint64_t ids, ending, stage;
    size_t count;

    if (!o || !o->is_arcade || !o->is_arcade(o->owner, &arcade))
        return MARVEL_ARCADE_END_UNAVAILABLE;
    if (!arcade)
        return MARVEL_ARCADE_END_WRONG_MODE;
    if (!o->has_current_stage || !o->has_current_stage(o->owner, &has_stage))
        return MARVEL_ARCADE_END_UNAVAILABLE;
    if (has_stage) {
        if (!o->next_typed_stage_ids || !o->current_is_last_level ||
            !o->next_typed_stage_ids(o->owner, &ids) ||
            !o->current_is_last_level(o->owner, &last))
            return MARVEL_ARCADE_END_UNAVAILABLE;
        if (last) {
            if (!o->set_credits_in_game || !o->current_general_ending ||
                !o->set_credits_in_game(o->owner, true) ||
                !o->current_general_ending(o->owner, &ending))
                return MARVEL_ARCADE_END_UNAVAILABLE;
            if (ending) {
                if (!o->set_only_cutscene_to_load || !o->set_cutscene_next_context ||
                    !o->set_only_cutscene_to_load(o->owner, ending) ||
                    !o->current_is_last_level(o->owner, &last) ||
                    !o->set_cutscene_next_context(o->owner, last ? MARVEL_ARCADE_END_CREDITS
                                                               : MARVEL_ARCADE_END_MISSION_SELECT))
                    return MARVEL_ARCADE_END_UNAVAILABLE;
                context = MARVEL_ARCADE_END_CUTSCENE;
            }
        } else if (ids) {
            if (!o->next_id_count || !o->next_id_count(o->owner, ids, &count))
                return MARVEL_ARCADE_END_UNAVAILABLE;
            if (count > 0) {
                if (!o->next_id_count(o->owner, ids, &count))
                    return MARVEL_ARCADE_END_UNAVAILABLE;
                if (count > 1)
                    context = MARVEL_ARCADE_END_MISSION_SELECT;
                else {
                    if (!o->resolve_first_stage_id || !o->switch_stage ||
                        !o->resolve_first_stage_id(o->owner, ids, &stage) ||
                        !o->switch_stage(o->owner, stage, false, false))
                        return MARVEL_ARCADE_END_UNAVAILABLE;
                    return stage ? MARVEL_ARCADE_END_STAGE_REQUESTED
                                 : MARVEL_ARCADE_END_NULL_STAGE_NOOP;
                }
            }
        }
    }

    if (!o->update_story_progression_achievements || !o->update_stage_challenge_achievements ||
        !o->switch_context_black ||
        !o->update_story_progression_achievements(o->owner) ||
        !o->update_stage_challenge_achievements(o->owner) ||
        !o->switch_context_black(o->owner, context, 1.0f, false, true))
        return MARVEL_ARCADE_END_UNAVAILABLE;
    return MARVEL_ARCADE_END_CONTEXT_REQUESTED;
}
