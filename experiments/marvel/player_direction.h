#ifndef MARVEL_PLAYER_DIRECTION_H
#define MARVEL_PLAYER_DIRECTION_H
#include <stdbool.h>

typedef struct MarvelMovementBinding {
    bool present,resolved_valid,digital_action_type;
    /* Original InputAction GetValue outputs after active device mapping.
     * Deadzone, smoothing and platform axis conversion happen upstream. */
    float right,left,up,down;
} MarvelMovementBinding;

typedef struct MarvelPlayerDirectionInput {
    bool local_normal,has_controller,has_scene,is_ko,cutscene,active_hero;
    bool is_main_hud,main_hud_paused,room_exit,nonzero_bot_direction;
    MarvelMovementBinding analog,digital;
} MarvelPlayerDirectionInput;

/* Source GamePlayerController sums both action vectors; Player.GetDirection
 * negates Y and normalizes once. Unsupported special movement fails without
 * creating a substitute. Outputs actual world-oriented direction or zero. */
bool marvel_player_direction(MarvelPlayerDirectionInput a,float *world_dx,float *world_dy);
#endif
