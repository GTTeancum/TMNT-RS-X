#ifndef MARVEL_COOKED_STAGE01_ROLES_H
#define MARVEL_COOKED_STAGE01_ROLES_H

#include "cooked_scene_read.h"

typedef enum MarvelCookedStageType {
    MARVEL_COOKED_STAGE_UNSUPPORTED, MARVEL_COOKED_STAGE_ENEMY,
    MARVEL_COOKED_STAGE_CUTSCENE_PLAYER, MARVEL_COOKED_STAGE_CAMERA_BLOCK,
    MARVEL_COOKED_STAGE_BEATEMUP_CAMERA, MARVEL_COOKED_STAGE_WAYPOINTS,
    MARVEL_COOKED_STAGE_CUTSCENE_NODE, MARVEL_COOKED_STAGE_PLAYER_SPAWN_POINT,
    MARVEL_COOKED_STAGE_ROOM_ENTRANCE,
    MARVEL_COOKED_STAGE_BASIC_ANIMATED, MARVEL_COOKED_STAGE_BASIC_SHADOW,
    MARVEL_COOKED_STAGE_CURVE, MARVEL_COOKED_STAGE_BREAKABLE,
    MARVEL_COOKED_STAGE_ENEMY_RUSHER, MARVEL_COOKED_STAGE_TROOPER_SHIELD,
    MARVEL_COOKED_STAGE_HEALTH_PICKUP, MARVEL_COOKED_STAGE_ENERGY_PICKUP,
    MARVEL_COOKED_STAGE_CUBE_PICKUP, MARVEL_COOKED_STAGE_CUBE_BREAKABLE,
    MARVEL_COOKED_STAGE_SOUND_TRIGGER, MARVEL_COOKED_STAGE_ANIMATED_SPAWNER,
    MARVEL_COOKED_STAGE_PARTICLE_FX, MARVEL_COOKED_STAGE_BEETLE
} MarvelCookedStageType;

typedef enum MarvelCookedRoleValueKind {
    MARVEL_ROLE_BOOL, MARVEL_ROLE_I32, MARVEL_ROLE_F32, MARVEL_ROLE_RGBA,
    MARVEL_ROLE_STRING, MARVEL_ROLE_GUID, MARVEL_ROLE_LIST_COUNT,
    MARVEL_ROLE_NESTED_OBJECT
} MarvelCookedRoleValueKind;

typedef struct MarvelCookedRoleField {
    const char *owner, *name;
    /* Path is outermost first; names and indices identify actual source list
     * instances, e.g. MeleeAttacks[2].AttackList[0]. Ordinary fields depth=0. */
    const char *list[2];
    size_t index[2], depth, width;
    MarvelCookedRoleValueKind kind;
    /* Typed ID wrapper tag, if any. This disambiguates AnimationID/SoundID,
     * AttackID, Derived<MeleeAttackStats>, SpawnSequenceID, etc. */
    MarvelCookedBytes wire_type;
    union {
        bool flag;
        int32_t intv[4];
        float floatv[3];
        uint8_t rgba[4];
        size_t count;
        MarvelCookedBytes text[2];
        MarvelCookedGuid guid[3];
    } value;
} MarvelCookedRoleField;

typedef bool (*MarvelCookedRoleFieldFn)(void *, const MarvelCookedRoleField *);

MarvelCookedStageType marvel_cooked_stage01_role_type(MarvelCookedBytes reader_name);

/* Bounded typed object payload after root cooked scene's common GObject2d
 * prefix. Calls visitor in serialized order; no field is blindly skipped.
 * On failure keep old cursor, discard any staged sink updates. On success
 * tail cursor reaches its exact row end. The caller still owns construction,
 * asset resolution and complete-object publication/registry identity. */
bool marvel_cooked_stage01_role_read(MarvelCookedReader *, MarvelCookedStageType,
                                     MarvelCookedRoleFieldFn, void *);

#endif
