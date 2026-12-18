#include "marvel_title_grid_phase.h"

static bool view(const MarvelTitleGridOps *ops, void *panel,
                 MarvelTitleGridView *v)
{
    return ops && ops->grid_view && ops->grid_view(panel, v) &&
           v->items && v->current < v->count;
}

MarvelCharacterGridResult marvel_title_grid_repair(
    const MarvelTitleGridOps *ops, void *panel)
{
    MarvelTitleGridView v;
    if (!view(ops, panel, &v) || !ops->set_selection ||
        !ops->update_character_selection)
        return MARVEL_GRID_INVALID;

    size_t next;
    MarvelCharacterGridResult result = marvel_character_grid_validate(
        v.items, v.count, v.current, &next);
    if (result == MARVEL_GRID_MOVED) {
        ops->set_selection(panel, next);
        ops->update_character_selection(panel);
    }
    return result;
}

bool marvel_title_grid_admitted_input(const MarvelTitleGridOps *ops, void *panel)
{
    if (!ops || !ops->set_selection || !ops->selection_changed ||
        !ops->clear_selection_animation || !ops->update_character_selection ||
        !ops->panel_status || !ops->emit_selection_change ||
        !ops->play_move_cursor_sound || !ops->menu_move ||
        !ops->menu_accept || !ops->menu_cancel || !ops->controller_kind ||
        !ops->confirm_character || !ops->cancel_character ||
        !ops->remove_nonhost_participant || !ops->update_enabled_characters)
        return false;

    float x, y;
    ops->menu_move(panel, &x, &y);
    MarvelTitleGridView v;
    if (!view(ops, panel, &v))
        return false;
    size_t next;
    MarvelCharacterGridResult moved = marvel_character_grid_move(
        v.items, v.count, v.current, x, y,
        v.max_move_distance, v.dot_restriction, &next);
    if (moved == MARVEL_GRID_INVALID)
        return false;
    if (moved == MARVEL_GRID_MOVED)
        ops->set_selection(panel, next);

    /* Stock reads actual HasChanged even when this directional call didn't
     * write. A preceding validation may have set it on the real control. */
    MarvelTitlePanelStatus status;
    if (ops->selection_changed(panel)) {
        ops->clear_selection_animation(panel);
        ops->update_character_selection(panel);
        ops->panel_status(panel, &status);
        if (status.present && status.local && status.has_selection_callback) {
            ops->emit_selection_change(panel);
            ops->play_move_cursor_sound(panel);
        }
    }
    if (ops->menu_accept(panel) || ops->controller_kind(panel) == 9) {
        ops->panel_status(panel, &status);
        if (status.present && status.local && status.has_confirm_callback &&
            !status.current_lock_latch) {
            ops->confirm_character(panel, status.selecting_main ? 0u : 1u);
            ops->update_enabled_characters(panel);
        }
        return true;
    }
    if (ops->menu_cancel(panel)) {
        ops->clear_selection_animation(panel);
        ops->panel_status(panel, &status);
        if (status.selecting_main) {
            if (status.present && !status.local_host)
                ops->remove_nonhost_participant(panel);
        } else if (status.present && status.local && status.has_cancel_callback) {
            ops->cancel_character(panel, status.secondary_used);
            ops->update_enabled_characters(panel);
        }
    }
    return true;
}
