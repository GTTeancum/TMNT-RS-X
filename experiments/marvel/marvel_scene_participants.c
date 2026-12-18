#include "marvel_scene_participants.h"

static unsigned seat_index(const MarvelSceneParticipants *registry, MarvelSceneIdentity participant)
{
    if (!registry || !participant)
        return MARVEL_SCENE_SEATS;
    for (unsigned i = 0; i < registry->count; ++i)
        if (registry->seats[i].participant == participant)
            return i;
    return MARVEL_SCENE_SEATS;
}

bool marvel_scene_bind_actor(MarvelSceneParticipants *registry, MarvelSceneIdentity participant,
                             int32_t player_id, unsigned hero_index, MarvelSceneIdentity actor)
{
    if (!registry || !participant || !actor || hero_index >= MARVEL_SCENE_HEROES_PER_SEAT)
        return false;

    unsigned at = seat_index(registry, participant);
    if (marvel_scene_actor_binding(registry, actor, NULL))
        return false;
    if (at != MARVEL_SCENE_SEATS) {
        MarvelSceneSeat *seat = &registry->seats[at];
        if (seat->player_id != player_id || seat->count != hero_index)
            return false;
        seat->actor[seat->count++] = actor;
        return true;
    }
    if (hero_index != 0 || registry->count == MARVEL_SCENE_SEATS)
        return false;

    /* OrderBy is stable on equal keys. The owner does normal participant-ID admission. */
    at = registry->count;
    while (at && registry->seats[at - 1].player_id > player_id)
        --at;
    for (unsigned i = registry->count; i > at; --i)
        registry->seats[i] = registry->seats[i - 1];
    registry->seats[at] = (MarvelSceneSeat){.participant = participant, .player_id = player_id,
                                          .actor = {actor, 0}, .count = 1};
    ++registry->count;
    return true;
}

bool marvel_scene_unbind_seat(MarvelSceneParticipants *registry, MarvelSceneIdentity participant)
{
    unsigned at = seat_index(registry, participant);
    if (at == MARVEL_SCENE_SEATS)
        return false;
    for (unsigned i = at + 1; i < registry->count; ++i)
        registry->seats[i - 1] = registry->seats[i];
    registry->seats[--registry->count] = (MarvelSceneSeat){0};
    return true;
}

MarvelSceneIdentity marvel_scene_actor_at(const MarvelSceneParticipants *registry,
                                          MarvelSceneIdentity participant, unsigned hero_index)
{
    const unsigned at = seat_index(registry, participant);
    if (at == MARVEL_SCENE_SEATS || hero_index >= registry->seats[at].count)
        return 0;
    return registry->seats[at].actor[hero_index];
}

bool marvel_scene_actor_binding(const MarvelSceneParticipants *registry, MarvelSceneIdentity actor,
                                MarvelSceneBinding *out)
{
    if (!registry || !actor)
        return false;
    for (unsigned s = 0; s < registry->count; ++s) {
        const MarvelSceneSeat *seat = &registry->seats[s];
        for (unsigned h = 0; h < seat->count; ++h) {
            if (seat->actor[h] != actor)
                continue;
            if (out)
                *out = (MarvelSceneBinding){seat->participant, actor, h};
            return true;
        }
    }
    return false;
}

bool marvel_scene_body_at(const MarvelSceneParticipants *registry, unsigned ordinal,
                          MarvelSceneBinding *out)
{
    if (!registry || !out)
        return false;
    for (unsigned s = 0; s < registry->count; ++s) {
        const MarvelSceneSeat *seat = &registry->seats[s];
        if (ordinal < seat->count) {
            *out = (MarvelSceneBinding){seat->participant, seat->actor[ordinal], ordinal};
            return true;
        }
        ordinal -= seat->count;
    }
    return false;
}

bool marvel_scene_representative(const MarvelSceneParticipants *registry, MarvelSceneIdentity participant,
                                 MarvelSceneReadPlayerFlag read, void *context, MarvelSceneIdentity *out)
{
    if (!registry || !out)
        return false;
    *out = 0;
    const unsigned at = seat_index(registry, participant);
    if (at == MARVEL_SCENE_SEATS)
        return true;
    if (!read)
        return false;
    const MarvelSceneSeat *seat = &registry->seats[at];
    const MarvelScenePlayerProperty order[] = {MARVEL_SCENE_ACTIVE_PLAYER_OBJECT, MARVEL_SCENE_RAW_ACTIVE};
    for (unsigned phase = 0; phase < sizeof(order) / sizeof(order[0]); ++phase)
        for (unsigned h = 0; h < seat->count; ++h) {
            bool matches;
            const MarvelSceneIdentity actor = seat->actor[h];
            if (!read(context, actor, order[phase], &matches))
                return false;
            if (matches) {
                *out = actor;
                return true;
            }
        }
    *out = seat->actor[0];
    return true;
}
