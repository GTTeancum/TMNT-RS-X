#ifndef MARVEL_TITLE_GRID_PHASE_H
#define MARVEL_TITLE_GRID_PHASE_H

#include "marvel_character_grid_nav.h"

/* Borrowed, actual shared Items. The owner keeps the list live for this
 * synchronous call and supplies the actual control's per-panel fields. */
typedef struct {
    const MarvelCharacterGridItem *items;
    size_t count, current;
    float max_move_distance, dot_restriction;
} MarvelTitleGridView;

/* Read from the existing participant/panel at the time of the request. */
typedef struct {
    bool present, local, local_host;
    bool selecting_main, secondary_used;
    bool current_lock_latch;
    bool has_selection_callback, has_confirm_callback, has_cancel_callback;
} MarvelTitlePanelStatus;

typedef struct {
    /* Obtain current values through real panel/menu input/controller owners. */
    bool (*grid_view)(void *, MarvelTitleGridView *);
    void (*menu_move)(void *, float *x, float *y);
    bool (*menu_accept)(void *);
    bool (*menu_cancel)(void *);
    int (*controller_kind)(void *);
    void (*panel_status)(void *, MarvelTitlePanelStatus *);

    /* Real control set_Selection writes index, HasChanged and cursor together. */
    void (*set_selection)(void *, size_t);
    bool (*selection_changed)(void *);
    void (*clear_selection_animation)(void *);
    void (*update_character_selection)(void *);
    void (*emit_selection_change)(void *);
    void (*play_move_cursor_sound)(void *);

    /* Real synchronous owner callbacks; do not replace by stage actor writes. */
    void (*confirm_character)(void *, unsigned slot);
    void (*cancel_character)(void *, bool secondary_used);
    void (*remove_nonhost_participant)(void *);
    void (*update_enabled_characters)(void *);
} MarvelTitleGridOps;

/* After actual per-panel flag rebuild, before FSM input. This does not send
 * SelectionChange or play sound. No assumptions about a missing participant. */
MarvelCharacterGridResult marvel_title_grid_repair(
    const MarvelTitleGridOps *, void *panel);

/* Mode 0 only, AFTER existing StateSelectCharacter input admission and LB/RB
 * palette handling. Returns false for an unsupported/incomplete host contract.
 * Accept branch, even if refused, consumes this phase before cancel. */
bool marvel_title_grid_admitted_input(const MarvelTitleGridOps *, void *panel);

#endif
