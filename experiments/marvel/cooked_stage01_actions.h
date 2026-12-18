#ifndef MARVEL_COOKED_STAGE01_ACTIONS_H
#define MARVEL_COOKED_STAGE01_ACTIONS_H
#include "cooked_scene_read.h"

typedef enum MarvelCookedCutsceneCastType {
    MARVEL_COOKED_CAST_GAME_OBJECT, MARVEL_COOKED_CAST_PLAYER, MARVEL_COOKED_CAST_ANIMATION
} MarvelCookedCutsceneCastType;

typedef struct MarvelCookedCutsceneCast {
    MarvelCookedCutsceneCastType kind;
    MarvelCookedGuid id;
    MarvelCookedBytes name, animation_set, start_animation, texture_path;
    MarvelCookedBytes game_object_name;
    uint8_t player_id;
    bool start_visible, horizontal_flipped, visible, start_horizontal_flipped, render_flash_texture;
    float alpha, initial_position[3], position[3], start_position[3];
} MarvelCookedCutsceneCast;

typedef enum MarvelCookedCutsceneActionType {
    MARVEL_COOKED_CUT_SPAWN_PLAYER, MARVEL_COOKED_CUT_TRANSLATE, MARVEL_COOKED_CUT_FOLLOW_PATH,
    MARVEL_COOKED_CUT_TELEPORT, MARVEL_COOKED_CUT_WAIT, MARVEL_COOKED_CUT_SET_ACTIVE,
    MARVEL_COOKED_CUT_SET_VISIBLE, MARVEL_COOKED_CUT_PLAY_SFX, MARVEL_COOKED_CUT_PLAY_ANIMATION,
    MARVEL_COOKED_CUT_VO_FROM_LIST, MARVEL_COOKED_CUT_ALPHA_FADE, MARVEL_COOKED_CUT_COLOR_FADE,
    MARVEL_COOKED_CUT_PLAY_MUSIC, MARVEL_COOKED_CUT_SCREEN_FADE, MARVEL_COOKED_CUT_SET_ALPHA,
    MARVEL_COOKED_CUT_SET_ANIM_COLOR
} MarvelCookedCutsceneActionType;

typedef struct MarvelCookedCutsceneAction {
    MarvelCookedCutsceneActionType kind;
    /* Stock overrides the base Cast with animation_cast only for PlayAnimation. */
    MarvelCookedGuid base_cast;
    bool blocking;
    union {
        struct {MarvelCookedGuid target_cast; float position[3];} place;
        struct {MarvelCookedGuid target_cast; float position[3], duration;
                int32_t ease_direction, ease_type;} translation;
        struct {MarvelCookedGuid target_cast; float duration;
                int32_t ease_direction, ease_type;} path;
        struct {MarvelCookedGuid animation_cast; MarvelCookedBytes id, fallback_name;
                int32_t loop;} animation;
        struct {bool needs_alive; size_t count;} voices;
        struct {bool loop; MarvelCookedBytes id;} music;
        struct {float duration; int32_t mode; uint8_t rgba[4];} fade;
        uint8_t rgba[4];
        float alpha;
        MarvelCookedBytes sound;
        float duration;
        bool flag;
    } u;
} MarvelCookedCutsceneAction;

typedef struct MarvelCookedVoice {
    MarvelCookedBytes character, sound;
} MarvelCookedVoice;

typedef struct MarvelCookedCutsceneOps {
    void *ctx;
    bool (*cast)(void *,size_t,const MarvelCookedCutsceneCast *);
    bool (*chapter_start)(void *,size_t,size_t);
    bool (*action)(void *,size_t,size_t,const MarvelCookedCutsceneAction *);
    bool (*voice)(void *,size_t,size_t,size_t,const MarvelCookedVoice *);
    bool (*chapter_end)(void *,size_t,MarvelCookedBytes);
    bool (*finish)(void *,bool);
} MarvelCookedCutsceneOps;

typedef enum MarvelCookedSpawnActionType {
    MARVEL_COOKED_SPAWN_TRIGGER, MARVEL_COOKED_SPAWN_PRIORITY,
    MARVEL_COOKED_SPAWN_DISABLE_PHYSICS, MARVEL_COOKED_SPAWN_ENABLE_PHYSICS,
    MARVEL_COOKED_SPAWN_INVULNERABILITY, MARVEL_COOKED_SPAWN_SET_POSITION,
    MARVEL_COOKED_SPAWN_RANDOM_FRAME, MARVEL_COOKED_SPAWN_DROP,
    MARVEL_COOKED_SPAWN_ATTACK, MARVEL_COOKED_SPAWN_PLAY_ANIMATION,
    MARVEL_COOKED_SPAWN_PLAY_CUSTOM_ANIMATION, MARVEL_COOKED_SPAWN_ANIMATION_SPEED,
    MARVEL_COOKED_SPAWN_PAUSE_ANIMATION, MARVEL_COOKED_SPAWN_RESUME_ANIMATION,
    MARVEL_COOKED_SPAWN_WAIT_TIME, MARVEL_COOKED_SPAWN_WAIT_ANIMATION,
    MARVEL_COOKED_SPAWN_VISIBILITY, MARVEL_COOKED_SPAWN_SHADOW_VISIBILITY,
    MARVEL_COOKED_SPAWN_FACE_PLAYERS, MARVEL_COOKED_SPAWN_JUMP,
    MARVEL_COOKED_SPAWN_WAIT_JUMP, MARVEL_COOKED_SPAWN_RUNIN,
    MARVEL_COOKED_SPAWN_SHAKE, MARVEL_COOKED_SPAWN_COLOR_SHIFT,
    MARVEL_COOKED_SPAWN_DROP_ATTACK_ANTIC, MARVEL_COOKED_SPAWN_DROP_ATTACK
} MarvelCookedSpawnActionType;

typedef struct MarvelCookedSpawnAction {
    MarvelCookedSpawnActionType kind;
    union {
        MarvelCookedBytes text;
        float number, offset[3];
        bool flag;
        struct {bool apply_to_shadow, visible;} visibility;
        struct {float additional_offset, offset[3]; bool align_with_target; int32_t position_mode;} attack;
        struct {float horizontal, vertical, speed; bool end_at_peak;} jump;
        struct {MarvelCookedBytes animation_override;
                bool fly_in_from_top, force_walk_speed, is_fly_in, is_landing, is_walk;
                float gravity_acceleration, gravity_max_speed, offscreen_distance, distance;} run;
        struct {bool can_rumble; float playback_duration, delay_initial, delay_repeat,
                duration, intensity[2];} shake;
        struct {bool fire_and_forget; float frame_interval; int32_t mode; size_t count;} color_shift;
        struct {float duration, fx_duration, target_area[2]; MarvelCookedBytes ground_fx;} drop_antic;
        struct {bool despawn_on_impact; MarvelCookedBytes actor;
                MarvelCookedGuid drop_attack[2], impact_attack[2]; float impact_radius, speed;} drop_attack;
    } u;
} MarvelCookedSpawnAction;

typedef struct MarvelCookedColorShiftStep {
    uint8_t rgba[4];
    float duration;
} MarvelCookedColorShiftStep;

typedef struct MarvelCookedSpawnSequenceOps {
    void *ctx;
    bool (*sequence_start)(void *,size_t,size_t);
    bool (*action)(void *,size_t,size_t,const MarvelCookedSpawnAction *);
    bool (*color_step)(void *,size_t,size_t,size_t,const MarvelCookedColorShiftStep *);
    bool (*sequence_end)(void *,size_t,MarvelCookedGuid,MarvelCookedBytes);
    bool (*finish)(void *,size_t);
} MarvelCookedSpawnSequenceOps;

typedef enum MarvelCookedActionResult {
    MARVEL_COOKED_ACTION_OK, MARVEL_COOKED_ACTION_MALFORMED,
    MARVEL_COOKED_ACTION_UNSUPPORTED_TAG, MARVEL_COOKED_ACTION_SINK_REJECTED
} MarvelCookedActionResult;

typedef struct MarvelCookedActionIssue {
    size_t at; /* start of unknown type tag, or the failing cursor */
    MarvelCookedBytes unsupported_tag; /* borrowed; set only for UNSUPPORTED_TAG */
} MarvelCookedActionIssue;

/* Full already-inflated asset payload. Stage visitor writes until OK;
 * on error discard all staged updates. Strings remain borrowed from bytes.
 * Any unrecognized wire type fails at its tag; no skips/marker search.
 * A NULL visitor is not a validator; all listed callbacks are mandatory. */
MarvelCookedActionResult marvel_cooked_cutscene_read(MarvelCookedBytes,const MarvelCookedCutsceneOps *,
                                                    MarvelCookedActionIssue *);
MarvelCookedActionResult marvel_cooked_spawn_sequences_read(MarvelCookedBytes,const MarvelCookedSpawnSequenceOps *,
                                                           MarvelCookedActionIssue *);

#endif
