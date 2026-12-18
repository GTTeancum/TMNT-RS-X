#ifndef MARVEL_COOKED_BOOT_SETTINGS_H
#define MARVEL_COOKED_BOOT_SETTINGS_H
#include "cooked_scene_read.h"

/* UI/platform/device authorization must not be inferred from a mode
 * flag. Provider paths/labels here are borrowed from the owned payload. */
typedef struct MarvelCookedBootEngineSettings {
    bool local_players_authoritative, allows_controller_hotswap_on_pc;
    bool default_3d_scenes, menu_allow_mouse, share_save_per_account;
    int32_t max_players, save_slots;
    float logical_resolution[2], default_attack_freeze_duration, input_double_tap_time;
    float camera_deadzone_horizontal[2], camera_deadzone_vertical[2];
    MarvelCookedBytes action_sets, font_list, default_hud, default_camera_template;
    MarvelCookedBytes save_filename;
} MarvelCookedBootEngineSettings;

typedef struct MarvelCookedBootMenuSettings {
    MarvelCookedBytes character_confirm, character_move, hero_and_map_music;
    MarvelCookedBytes main_menu_music, cursor_move, menu_confirm, menu_exit, palette_change;
    MarvelCookedBytes player_join[4], player_swap;
} MarvelCookedBootMenuSettings;

/* Strict full exact reads; no output modification on any error. No original
 * platform service tokens/settings are returned or used by these APIs. */
bool marvel_cooked_boot_engine_settings(MarvelCookedBytes,MarvelCookedBootEngineSettings *);
bool marvel_cooked_boot_menu_settings(MarvelCookedBytes,MarvelCookedBootMenuSettings *);
#endif
