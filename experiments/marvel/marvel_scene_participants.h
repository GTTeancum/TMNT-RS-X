#ifndef MARVEL_SCENE_PARTICIPANTS_H
#define MARVEL_SCENE_PARTICIPANTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { MARVEL_SCENE_SEATS = 4, MARVEL_SCENE_HEROES_PER_SEAT = 2 };
typedef uint64_t MarvelSceneIdentity; /* zero is absent; never a cast of a native pointer */

typedef struct {
    MarvelSceneIdentity participant;
    int32_t player_id; /* sort key from actual PlayerInfo; not a controller port or hero index */
    MarvelSceneIdentity actor[MARVEL_SCENE_HEROES_PER_SEAT];
    unsigned count;
} MarvelSceneSeat;

typedef struct {
    MarvelSceneSeat seats[MARVEL_SCENE_SEATS];
    unsigned count;
} MarvelSceneParticipants;

typedef enum {
    MARVEL_SCENE_ACTIVE_PLAYER_OBJECT, /* actual virtual IsActivePlayerObject, not control */
    MARVEL_SCENE_RAW_ACTIVE           /* actual GameObject Active */
} MarvelScenePlayerProperty;

typedef bool (*MarvelSceneReadPlayerFlag)(void *context, MarvelSceneIdentity actor,
                                          MarvelScenePlayerProperty what, bool *out);

typedef struct {
    MarvelSceneIdentity participant;
    MarvelSceneIdentity actor;
    unsigned hero_index;
} MarvelSceneBinding;

/* Scene-local mapping, not PlayerManager. Call after real object adoption and
   assigning the fixed actor PlayerIndex, before real SpawnIn. No activation. */
bool marvel_scene_bind_actor(MarvelSceneParticipants *registry, MarvelSceneIdentity participant,
                             int32_t player_id, unsigned hero_index, MarvelSceneIdentity actor);
/* Use after both actor callbacks on participant removal; does not dispose actors. */
bool marvel_scene_unbind_seat(MarvelSceneParticipants *registry, MarvelSceneIdentity participant);
MarvelSceneIdentity marvel_scene_actor_at(const MarvelSceneParticipants *registry,
                                          MarvelSceneIdentity participant, unsigned hero_index);
bool marvel_scene_actor_binding(const MarvelSceneParticipants *registry, MarvelSceneIdentity actor,
                                MarvelSceneBinding *out);
/* Ordered seat/hero flattening by value. Returns false when ordinal is absent. */
bool marvel_scene_body_at(const MarvelSceneParticipants *registry, unsigned ordinal,
                          MarvelSceneBinding *out);
/* Actual Scene2d.GetPlayer fallback. Success with zero actor means no seat. */
bool marvel_scene_representative(const MarvelSceneParticipants *registry, MarvelSceneIdentity participant,
                                 MarvelSceneReadPlayerFlag read, void *context, MarvelSceneIdentity *out);

#endif
