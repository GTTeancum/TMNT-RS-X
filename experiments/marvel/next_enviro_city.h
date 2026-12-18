#ifndef MARVEL_NEXT_ENVIRO_CITY_H
#define MARVEL_NEXT_ENVIRO_CITY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Authored single Enviro_Level01_EnviroSSCity action/controller. There are
 * no timers standing in for the normal actor snapshot or event playback. */
typedef uint64_t MarvelEnviroCharacterId; /* resolved CharacterInfo identity */

typedef struct MarvelEnviroData {
    const char *data_path;
    const char *character_id;
    const char *cue;
    unsigned cast_count, action_count, vo_count;
    bool is_voice_list, action_has_cast, action_blocking, needs_to_be_alive;
    bool wait_until_players_ready, block_wave_completion;
    bool can_send_cutscene_lock, camera_takeover, fade_out_music_on_start;
    bool hide_bodies, pause_player_ko, render_overlay, boss_intro;
    bool start_on_reset, can_start_without_authority;
} MarvelEnviroData;

typedef enum MarvelEnviroPhase {
    MARVEL_ENVIRO_IDLE, MARVEL_ENVIRO_PLAYING, MARVEL_ENVIRO_FINISHED
} MarvelEnviroPhase;

typedef struct MarvelEnviroView {
    bool active, authority, audio_initialized;
    bool network_host_synched, host_send_cutscene_end;
    bool forced_spawn_position_nonzero, force_spawn_skips_this;
    bool level_start_cutscene_disabled;
} MarvelEnviroView;
typedef struct MarvelEnviroRosterEntry {
    bool is_player, active, ko;
    MarvelEnviroCharacterId current_character; /* zero if null */
} MarvelEnviroRosterEntry;

typedef enum MarvelEnviroEffectKind {
    MARVEL_ENVIRO_BASE_GAMEOBJECT_RESET, MARVEL_ENVIRO_FADE_RESET,
    MARVEL_ENVIRO_SET_START_ACTIVE, MARVEL_ENVIRO_SET_ACTIVE,
    MARVEL_ENVIRO_SET_NATIVE_PHASE, MARVEL_ENVIRO_SET_FORCE_NETWORK_SYNC,
    MARVEL_ENVIRO_SET_BACKGROUND_BLACK,
    MARVEL_ENVIRO_BASE_GAMEOBJECT_TICK, MARVEL_ENVIRO_FADE_TICK
} MarvelEnviroEffectKind;
typedef struct MarvelEnviroEffect {
    MarvelEnviroEffectKind kind;
    MarvelEnviroPhase phase;
    float dt;
    bool value;
} MarvelEnviroEffect;

typedef struct MarvelEnviroOps {
    void *actor;
    bool (*observe)(void *, MarvelEnviroView *);
    bool (*apply)(void *, MarvelEnviroEffect);
    /* Must return actual CharacterInfo handle; real missing CharacterID
     * resolves as zero, distinct from inability to resolve/observe. */
    bool (*resolve_character)(void *, const char *id, MarvelEnviroCharacterId *);
    bool (*roster_count)(void *, size_t *);
    bool (*roster_at)(void *, size_t index, MarvelEnviroRosterEntry *);
    /* SoundID.GetIndex result: -1 is an observed not-found, false is unknown
     * or intake failure. The registered audio subsystem owns the event. */
    bool (*sound_index)(void *, const char *cue, int *out);
    /* Source global ParisMath._random, not a private sound RNG. Range is
     * System.Random.Next(0,1), upper exclusive. Never skip width-one call. */
    bool (*random_next)(void *, int min, int max_exclusive, int *out);
    /* Requests actual indexed PlaySound; false means interface failure, not
     * native event gating/mute/etc. No assertion of audibility from success. */
    bool (*play_indexed)(void *, int sound_index, int emitter_id);
    /* Used only by optional action IsDone query, never by controller Tick. */
    bool (*is_sound_playing)(void *, int sound_index, bool *);
} MarvelEnviroOps;

typedef struct MarvelEnviroCity {
    MarvelEnviroPhase phase;
    float time;
    int cached_sound_index, selected_sound_index;
    bool initialized, reset, fault, in_tick;
    bool enumerator_active, wait_until_ready, action_started;
} MarvelEnviroCity;

bool marvel_enviro_city_init(MarvelEnviroCity *, const MarvelEnviroData *);
/* Real scoped CutscenePlayer.Reset; uses only base GameObject Fade effects
 * through adapter. Must not invoke an additional CutscenePlayer.Reset/Tick. */
bool marvel_enviro_city_reset(MarvelEnviroCity *, const MarvelEnviroOps *);
/* Adapter runs base GameObject2d.ProcessMessage before this specialized branch.
 * #11 sets Active (not StartActive and not Playing); #35/#36/#37 are no-ops. */
bool marvel_enviro_city_message(MarvelEnviroCity *, const MarvelEnviroOps *, uint8_t message);
/* Called only when the stock scene snapshot schedules this actor. Do not
 * recheck live Active as a tick filter mid-snapshot. */
bool marvel_enviro_city_tick(MarvelEnviroCity *, const MarvelEnviroOps *, float dt);
bool marvel_enviro_city_controller_finished(const MarvelEnviroCity *);
bool marvel_enviro_city_counts(const MarvelEnviroCity *, bool active);
bool marvel_enviro_city_action_done(const MarvelEnviroCity *, const MarvelEnviroOps *, bool *);

#endif
