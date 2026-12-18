#ifndef MARVEL_PLAYER_STOCK_PAD_H
#define MARVEL_PLAYER_STOCK_PAD_H
#include <stdint.h>
#include "player_direction.h"

typedef struct MarvelStockPad {
    int16_t sdl_left_x,sdl_left_y;
    bool dpad_up,dpad_down,dpad_left,dpad_right;
    /* Actual caller action gating (reset or higher-priority action).
     * Direction order is up/down/left/right. */
    unsigned suppressed_analog,suppressed_digital;
    bool original_local_mapping;
} MarvelStockPad;

typedef struct MarvelStockPadActions {
    MarvelMovementBinding analog,digital;
} MarvelStockPadActions;

/* Owned default local Player InputActions and the SDL2 path of FNA. This
 * takes actual signed SDL axis samples and real D-pad state, not a screen
 * direction guessed from last input. The normal player owns final gates,
 * sum, Y interpretation and normalization, via player_direction. */
bool marvel_player_stock_pad_actions(MarvelStockPad a,MarvelStockPadActions *out);
#endif
