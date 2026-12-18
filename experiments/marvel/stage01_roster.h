#ifndef MARVEL_STAGE01_ROSTER_H
#define MARVEL_STAGE01_ROSTER_H

#include "stage01_boot.h"

typedef struct MarvelNYPosition { float x, y, z; } MarvelNYPosition;

typedef struct MarvelNYHeroData {
    MarvelStage01Id info;      /* actual CharacterInfo */
    int character_index, palette_index, hp;
    const char *actor_template; /* authored CharacterInfo path, not a guessed type */
    bool slot_used, disabled;
} MarvelNYHeroData;

/* Same source readiness predicate: valid slots and nonnegative palettes,
 * not whether any gameplay actor has been created or selected. */
size_t marvel_ny_ready_hero_count(const MarvelNYHeroData *, size_t);

typedef struct MarvelNYSeatActor {
    MarvelStage01Id actor;
    bool active, active_player_object;
} MarvelNYSeatActor;

/* Native Scene2d.GetPlayer preference per existing seat map:
 * first actual active player object, else first Active, else list[0]. */
MarvelStage01Id marvel_ny_seat_get_player(const MarvelNYSeatActor *, size_t);

typedef struct MarvelNYCatalogOps {
    void *world;
    bool (*global_content_scope)(void *, bool enter);
    size_t (*character_count)(void *);
    /* Actual CharacterManager registry after ListPriority sorting. */
    bool (*character)(void *, size_t, MarvelNYHeroData *);
    bool (*init_character)(void *, MarvelStage01Id info);
    bool (*add_global_pool)(void *, const char *template_path, unsigned engine_max_players);
} MarvelNYCatalogOps;

/* Stock CharacterManager.Setup's catalog-to-pool working order; do not
 * preload only the selected pair or allocate dummy classes for other entries. */
bool marvel_ny_prepare_character_catalog(const MarvelNYCatalogOps *, unsigned engine_max_players);

typedef struct MarvelNYPoolObject {
    MarvelStage01Id entry, actor; /* independent native GameObjectData & typed IPlayer handles */
    bool initialized;
} MarvelNYPoolObject;

typedef struct MarvelNYSpawnView {
    bool initialized, joining_network, spawner_enabled, can_currently_spawn;
    bool is_local, already_mapped;
    unsigned hero_limit;
} MarvelNYSpawnView;

typedef struct MarvelNYSpawnOps {
    void *world;
    bool (*view)(void *, MarvelStage01Id seat, MarvelNYSpawnView *);
    /* Direct native PlayerInfo.GetActorTemplate, including readiness and
     * valid settings. Empty success means the original request is rejected. */
    bool (*get_template)(void *, MarvelStage01Id seat, unsigned hero, const char **);
    bool (*ordinary_spawn_point)(void *, MarvelStage01Id seat, bool at_spawn_point,
                                  MarvelNYPosition *);
    /* Lock and choose native disposed pooled GameObjectData, growing via real
     * AddPoolInternal if necessary. Uses global actor pool, Guid.Empty and
     * authority index -1; both explicit networking flags are false. */
    bool (*take_from_pool)(void *, const char *template_path, MarvelNYPoolObject *);
    bool (*release_pool_scope)(void *);
    bool (*set_scene)(void *, MarvelStage01Id actor);
    bool (*scene_append)(void *, MarvelNYPoolObject); /* native AddGameObject(entry,true), including OnObjectAdded */
    /* Clear Disposed; set InitialPosition, StartActive=true and Creator=none. */
    bool (*set_spawn_properties)(void *, MarvelStage01Id actor, MarvelNYPosition);
    bool (*actor_init)(void *, MarvelStage01Id actor);
    bool (*actor_reset)(void *, MarvelStage01Id actor);
    bool (*actor_post_reset)(void *, MarvelStage01Id actor);
    bool (*actor_load)(void *, MarvelStage01Id actor);
    bool (*actor_spawned)(void *, MarvelStage01Id actor);
    bool (*set_player_index)(void *, MarvelStage01Id actor, unsigned index);
    bool (*insert_seat_actor)(void *, MarvelStage01Id seat, MarvelStage01Id actor, bool first);
    bool (*sort_scene_seats)(void *); /* native ascending PlayerID, first addition only */
    bool (*spawn_in)(void *, MarvelStage01Id seat, MarvelStage01Id actor,
                     bool at_spawn_point, bool force_spawn);
    bool (*reset_body_prediction)(void *, MarvelStage01Id actor); /* truthful no-body no-op */
    bool (*current_hero_index)(void *, MarvelStage01Id seat, unsigned *);
    bool (*set_active)(void *, MarvelStage01Id actor, bool);
    bool (*send_spawn_message_17)(void *, MarvelStage01Id seat);
} MarvelNYSpawnOps;

typedef enum MarvelNYSpawnResult {
    MARVEL_NY_SPAWN_REJECTED, MARVEL_NY_SPAWN_OK, MARVEL_NY_SPAWN_INCOMPLETE
} MarvelNYSpawnResult;

/* Native local Story two-hero Scene2d.SpawnPlayer path. A failed side effect
 * is not transactional; report as incomplete and do not reuse stale mapping. */
MarvelNYSpawnResult marvel_ny_spawn_seat_pair(const MarvelNYSpawnOps *, MarvelStage01Id seat,
        MarvelNYPosition requested, bool at_spawn_point, bool force_spawn,
        MarvelStage01Id out_actors[2]);

typedef struct MarvelNYSwapView {
    MarvelStage01Id seat;
    float action_back_buffer;
    unsigned hero_limit, current_hero;
    bool controller_action_released; /* IsReleased, not IsJustReleased */
    bool cutscene_owned, just_swapped;
} MarvelNYSwapView;

typedef struct MarvelNYSwapOps {
    void *world;
    bool (*view)(void *, MarvelStage01Id outgoing, MarvelNYSwapView *);
    bool (*clear_swap_buffer)(void *, MarvelStage01Id outgoing);
    bool (*hero_data)(void *, MarvelStage01Id seat, unsigned slot, MarvelNYHeroData *);
    /* Map lookups must use the existing seat's index list. Do not spawn. */
    bool (*mapped_actor)(void *, MarvelStage01Id seat, unsigned slot,
                         MarvelStage01Id *actor, bool *active);
    bool (*normal_swap_energy)(void *, MarvelStage01Id outgoing, bool *accepted);
    bool (*partner_ko_sound)(void *, MarvelStage01Id outgoing);
    bool (*validated_team_target)(void *, MarvelStage01Id outgoing, MarvelStage01Id *target);
    bool (*set_current_hero)(void *, MarvelStage01Id seat, unsigned slot);
    bool (*set_just_swapped)(void *, MarvelStage01Id seat, bool);
    bool (*swap_exit_and_menu_sounds)(void *, MarvelStage01Id outgoing);
    bool (*activate_mapped_hero)(void *, MarvelStage01Id incoming, MarvelStage01Id outgoing,
                                 MarvelStage01Id validated_target); /* native Activate(..., help=0) */
    bool (*hud_on_switch)(void *, MarvelStage01Id seat); /* truthful no-HUD no-op */
} MarvelNYSwapOps;

typedef enum MarvelNYSwapResult {
    MARVEL_NY_SWAP_NO_ACTION, MARVEL_NY_SWAP_REJECTED,
    MARVEL_NY_SWAP_ACCEPTED, MARVEL_NY_SWAP_INCOMPLETE
} MarvelNYSwapResult;

/* Plain direct swap when native state calls CheckHeroSwap, only local.
 * Inactive secondary actor is already in the original camera Targets.
 * Current index changes target/control eligibility before outgoing FX ends. */
MarvelNYSwapResult marvel_ny_local_tap_swap(const MarvelNYSwapOps *, MarvelStage01Id outgoing);

/* Called at native Player.PostTick boundary after Character.PostTick.
 * A positive Scene FreezeFrameDuration returns without clearing. */
bool marvel_ny_swap_post(const MarvelNYSwapOps *, MarvelStage01Id real_seat, float scene_freeze);

#endif
