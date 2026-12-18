#include "stage01_boot.h"
#include <string.h>

const char marvel_stage01_scene_path[] = "Level\\Scene2d\\Level01\\Level01";
const char marvel_stage01_illustration_path[] = "Cutscenes\\Level01Illustration\\Intro";
static const char base_path[] = "Level\\Scene2d\\Level01\\Level01Art";
static const char playfield_path[] = "Level\\Playfield\\Level01\\Level01";
enum { AUTHORED_COUNT = 417, STOCK_PLAYFIELD_INSERTS = 2 };

typedef struct Role {
    size_t slot;
    const char *guid, *name, *native_class;
} Role;

static const Role roles[] = {
    {13, "1f7bfe0e-6ff7-42d2-8cbd-cb1b5040e1d1", "PlayerSpawner", "PlayerSpawnPoint"},
    {14, "aa2dbe56-2c84-4bfa-9b9e-7cad3aa6f192", "Camblock_Intro", "CameraBlockTrigger"},
    {15, "3b42b530-3fc1-486d-8e64-628cf5699011", "BeatEmUpCamera", "BeatEmUpCamera"},
    {16, "e945041d-f76b-4670-91eb-8b893042064d", "WaypointContainer", "WaypointContainer"},
    {62, "4c787ba4-7a6b-4e74-b310-89f9e2a15d79", "CamBlock_01", "CameraBlockTrigger"},
    {74, "9588a93d-2285-4bf5-a67d-87b929ec9954", "IntroCutscene", "CutscenePlayer"},
    {124, "03315a2d-a707-4bff-95a9-b9a203204fc2", "Player0Spawn", "CutsceneNode"}
};
enum { SPAWNER, INTRO, CAMERA, WAYPOINT, CITY, ROOM_INTRO, CAST_TARGET, ROLE_COUNT };

static bool eq(const char *a, const char *b)
{
    return a != NULL && b != NULL && strcmp(a, b) == 0;
}

static bool fail(MarvelStage01Boot *b, MarvelStage01Step s)
{
    b->failed = true;
    b->failed_step = s;
    return false;
}

static bool step(MarvelStage01Boot *b, const MarvelStage01Ops *o,
                 MarvelStage01Step s, const char *path)
{
    return o->step(o->world, s, path) || fail(b, s);
}

static bool require_ops(const MarvelStage01Ops *o)
{
    return o && o->step && o->describe && o->object_count && o->object_at &&
           o->actor && o->entrance && o->bind_hooks;
}

static bool object(const MarvelStage01Ops *o, size_t i, MarvelStage01Object *out)
{
    *out = (MarvelStage01Object){0};
    return o->object_at(o->world, i, out) && out->id != 0 && out->native_class &&
           out->native_class[0] != '\0' && out->name;
}

static bool authored(const MarvelStage01Ops *o, size_t offset, MarvelStage01Id ids[ROLE_COUNT])
{
    MarvelStage01Object obj;
    size_t i, role = 0;
    if (o->object_count(o->world) != AUTHORED_COUNT + offset)
        return false;
    for (i = 0; i < AUTHORED_COUNT; ++i) {
        if (!object(o, i + offset, &obj) || !obj.guid || !obj.guid[0] ||
            !eq(obj.template_path, "") || obj.child_count != 0 || !obj.saveable)
            return false;
        if (role == ROLE_COUNT || i != roles[role].slot)
            continue;
        if (!eq(obj.guid, roles[role].guid) || !eq(obj.name, roles[role].name) ||
            !eq(obj.native_class, roles[role].native_class) ||
            ((role == INTRO || role == CITY || role == ROOM_INTRO) && !obj.start_active))
            return false;
        if (!offset)
            ids[role] = obj.id;
        else if (ids[role] != obj.id)
            return false;
        ++role;
    }
    return role == ROLE_COUNT;
}

static bool overlays(const MarvelStage01Ops *o)
{
    MarvelStage01Object front, back;
    return object(o, 0, &front) && object(o, 1, &back) && front.id != back.id &&
           front.saveable && back.saveable &&
           eq(front.native_class, "ColorOverlayGameObject") &&
           eq(back.native_class, "ColorOverlayGameObject") &&
           eq(front.name, "OVERLAY_ForegroundColorOverlay") &&
           eq(back.name, "OVERLAY_BackgroundColorOverlay");
}

static bool world_data(const MarvelStage01Ops *o)
{
    MarvelStage01WorldData d = {0};
    return o->describe(o->world, &d) && d.cooked &&
           eq(d.main_path, marvel_stage01_scene_path) &&
           eq(d.serialized_base_path, base_path) && eq(d.playfield_path, playfield_path) &&
           eq(d.hud_class, "Paris.Game.HUD.MainHUD") && eq(d.music, "01_NYC") &&
           d.group_count == 185 && d.activation_groups == d.group_count &&
           d.playfield_version == 3 && d.playfield_layers == 3 && d.is_3d &&
           d.spawner_enabled_on_start;
}

static bool entrances(const MarvelStage01Ops *o)
{
    bool have_default = false;
    size_t i = o->object_count(o->world);
    while (i != 0) {
        MarvelStage01Object obj;
        if (!object(o, --i, &obj))
            return false;
        if (!eq(obj.native_class, "RoomEntrance") && !eq(obj.native_class, "PlayerSpawnPoint"))
            continue;
        if (!o->entrance(o->world, obj.id, obj.name, !have_default))
            return false;
        have_default = true;
    }
    return have_default;
}

static bool registry(MarvelStage01Boot *b, const MarvelStage01Ops *o)
{
    size_t i, n;
    if (!step(b, o, MARVEL_NY_REGISTRY_CLEAR, NULL))
        return false;
    n = o->object_count(o->world);
    for (i = 0; i < n; ++i) {
        MarvelStage01Object obj;
        if (!object(o, i, &obj) || !obj.guid || !obj.guid[0] ||
            !o->actor(o->world, MARVEL_NY_ATTACH_REGISTRY, obj.id))
            return fail(b, MARVEL_NY_REGISTRY_CLEAR);
    }
    return true;
}

bool marvel_stage01_boot(MarvelStage01Boot *b, const MarvelStage01Ops *o)
{
    MarvelStage01Id ids[ROLE_COUNT] = {0};
    if (!b || !require_ops(o) || b->failed || b->native_initialized)
        return false;
    if (!step(b, o, MARVEL_NY_STAGE_CONTEXT_INIT, NULL) ||
        !step(b, o, MARVEL_NY_UNLOAD_SCENE, marvel_stage01_scene_path) ||
        !step(b, o, MARVEL_NY_LOAD_SCENE, marvel_stage01_scene_path))
        return false;
    if (!world_data(o) || !authored(o, 0, ids))
        return fail(b, MARVEL_NY_LOAD_SCENE);
    if (!step(b, o, MARVEL_NY_ATTACH_ROOM_INFO, NULL))
        return false;
    if (!entrances(o))
        return fail(b, MARVEL_NY_ATTACH_ROOM_INFO);
    if (!step(b, o, MARVEL_NY_SCENE_INIT_PREAMBLE, NULL) || !registry(b, o))
        return false;
    if (!o->bind_hooks(o->world, ids[INTRO], ids[CITY], ids[CAMERA], ids[WAYPOINT],
                       ids[ROOM_INTRO], ids[CAST_TARGET]))
        return fail(b, MARVEL_NY_SCENE_INIT_PREAMBLE);
    if (!step(b, o, MARVEL_NY_PLAYFIELD_INIT, NULL))
        return false;
    if (!overlays(o) || !authored(o, STOCK_PLAYFIELD_INSERTS, ids))
        return fail(b, MARVEL_NY_PLAYFIELD_INIT);
    if (!step(b, o, MARVEL_NY_HUD_INIT_AND_DEVICE_HOOK, NULL) ||
        !step(b, o, MARVEL_NY_SCENE_RESET_PREAMBLE, NULL) || !registry(b, o) ||
        !step(b, o, MARVEL_NY_GROUPS_AND_HUD_RESET, NULL) ||
        !step(b, o, MARVEL_NY_PLAYFIELD_RESET, NULL) ||
        !step(b, o, MARVEL_NY_SCENE_RESET_TAIL, NULL) ||
        !step(b, o, MARVEL_NY_SCENE_LATCH_CAMERAS_INFO_INIT, NULL) ||
        !step(b, o, MARVEL_NY_REGISTER_FIRST_ROOM, marvel_stage01_scene_path) ||
        !step(b, o, MARVEL_NY_LOSE_FOCUS, NULL))
        return false;
    b->intro = ids[INTRO]; b->city = ids[CITY];
    b->camera = ids[CAMERA]; b->waypoint = ids[WAYPOINT];
    b->room_intro = ids[ROOM_INTRO]; b->first_cast_target = ids[CAST_TARGET];
    b->native_initialized = true;
    return true;
}

static bool focus_actors(MarvelStage01Boot *b, const MarvelStage01Ops *o, MarvelStage01ActorOp op)
{
    size_t i = o->object_count(o->world);
    while (i != 0) {
        MarvelStage01Object obj;
        if (!object(o, --i, &obj) || !o->actor(o->world, op, obj.id))
            return fail(b, MARVEL_NY_REGAIN_FOCUS_PREFIX);
    }
    return true;
}

bool marvel_stage01_first_focus(MarvelStage01Boot *b, const MarvelStage01Ops *o)
{
    if (!b || !require_ops(o) || b->failed || !b->native_initialized || b->focused)
        return false;
    if (!step(b, o, MARVEL_NY_STAGE_RESET_PREAMBLE, NULL) ||
        !step(b, o, MARVEL_NY_SWITCH_ACTIVE_NO_FOCUS, NULL) ||
        !step(b, o, MARVEL_NY_LOSE_FOCUS, NULL) ||
        !step(b, o, MARVEL_NY_SWITCH_ACTIVE_NO_FOCUS, NULL) ||
        !step(b, o, MARVEL_NY_REGAIN_FOCUS_PREFIX, NULL) ||
        !focus_actors(b, o, MARVEL_NY_ACTOR_REGAIN_FOCUS) ||
        !focus_actors(b, o, MARVEL_NY_ACTOR_POST_REGAIN_FOCUS) ||
        !step(b, o, MARVEL_NY_REGAIN_FOCUS_TAIL, NULL) ||
        !step(b, o, MARVEL_NY_STAGE_RESET_TAIL, NULL))
        return false;
    b->focused = true;
    return true;
}
