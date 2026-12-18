#ifndef MARVEL_MENU_MOVE_STOCK_H
#define MARVEL_MENU_MOVE_STOCK_H

#include <stdbool.h>
#include <stdint.h>

enum {
    MARVEL_MENU_UP, MARVEL_MENU_DOWN, MARVEL_MENU_LEFT, MARVEL_MENU_RIGHT,
    MARVEL_MENU_CARDINALS
};

/* Caller supplies logical edges matching authenticated stock D-pad button IDs,
 * and the actual SDL LEFTX/LEFTY, before Xbox engine integer quantization. */
typedef struct {
    int16_t left_x, left_y;
    bool connected;
    bool dpad[MARVEL_MENU_CARDINALS];
} MarvelMenuRawPad;

typedef struct {
    float x, y;
    bool connected;
    bool dpad[MARVEL_MENU_CARDINALS];
} MarvelMenuPad;

typedef struct {
    float deadzone, initial_delay, repeat_delay;
} MarvelMenuMoveRow;

/* Use the real four action-ID children and their controller-type identity.
 * Callers must not clear or replace this per context, slot, focus or render. */
typedef struct {
    bool armed;
    float remaining;
} MarvelMenuRepeat;
typedef struct {
    MarvelMenuRepeat row[MARVEL_MENU_CARDINALS];
} MarvelMenuMoveRepeat;

/* Stock SDL FNA local-left-stick projection only. Pass actual disconnected/
 * inactive/disabled state, never treat a retained stale axis as live. */
MarvelMenuPad marvel_menu_pad_project(MarvelMenuRawPad raw);

/* Requires stock unmodified local controller binding and real typed values
 * for the four menu rows. action_reset is the shared current InputAction flag
 * snapshot for these four actions, not the ID wrapper's nullable timer. */
void marvel_menu_move_just(MarvelMenuMoveRepeat *repeat,
    const MarvelMenuMoveRow rows[MARVEL_MENU_CARDINALS],
    const bool action_reset[MARVEL_MENU_CARDINALS],
    const MarvelMenuPad *previous, const MarvelMenuPad *current,
    float *x, float *y);

/* Only at the actual MenuController.Tick wrapper phase, after context reads.
 * The wrapper's underlying InputAction.Tick has cleared WasJustReset before
 * checking held state. Each actual wrapper/controller tick is significant. */
void marvel_menu_move_tick(MarvelMenuMoveRepeat *repeat,
    const MarvelMenuMoveRow rows[MARVEL_MENU_CARDINALS],
    const MarvelMenuPad *current, float dt);

#endif
