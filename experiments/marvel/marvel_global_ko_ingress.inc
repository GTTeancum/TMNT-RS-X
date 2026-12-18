/* Opt-in source excerpt, not a native checkout edit. Use only at the
 * selected product's verified native ordinary Enemy or Boss inherited constructor edge. */
#include "scene.h"

typedef enum MarvelGlobalKORoute {
    MARVEL_GLOBAL_KO_NOT_SELECTED,
    MARVEL_GLOBAL_KO_VERIFIED_DISCONNECTED_BASE,
    MARVEL_GLOBAL_KO_OTHER,
    MARVEL_GLOBAL_KO_VERIFIED_DISCONNECTED_BOSS_BASE
} MarvelGlobalKORoute;

typedef enum MarvelGlobalKOAuthority {
    MARVEL_GLOBAL_KO_AUTHORITY_UNAVAILABLE,
    MARVEL_GLOBAL_KO_NOT_AUTHORITATIVE,
    MARVEL_GLOBAL_KO_AUTHORITATIVE
} MarvelGlobalKOAuthority;

typedef enum MarvelGlobalKOIngressResult {
    MARVEL_GLOBAL_KO_IGNORED,
    MARVEL_GLOBAL_KO_UNSUPPORTED,
    MARVEL_GLOBAL_KO_UNAVAILABLE,
    MARVEL_GLOBAL_KO_DELIVERED,
    MARVEL_GLOBAL_KO_OWNER_ERROR
} MarvelGlobalKOIngressResult;

typedef bool (*MarvelGlobalKOPublisher)(void *,Scene *,SceneObject *sender);

/* Caller must already be executing the actual validated exclusive base constructor site,
 * after the release request and before Die. The publisher synchronously
 * emits the semantic #76 edge (original sender, null payload) to the real
 * selected stage/result owner. This excerpt owns no counter and does not
 * turn a state label, death flag, per-player reward, or KO credit into proof. */
static inline MarvelGlobalKOIngressResult marvel_emit_global_enemy_ko(
    MarvelGlobalKORoute route,MarvelGlobalKOAuthority authority,
    Scene *scene,SceneObject *sender,MarvelGlobalKOPublisher publish,void *ctx)
{
    if(route==MARVEL_GLOBAL_KO_NOT_SELECTED) return MARVEL_GLOBAL_KO_IGNORED;
    if(route!=MARVEL_GLOBAL_KO_VERIFIED_DISCONNECTED_BASE&&
       route!=MARVEL_GLOBAL_KO_VERIFIED_DISCONNECTED_BOSS_BASE) return MARVEL_GLOBAL_KO_UNSUPPORTED;
    if(authority==MARVEL_GLOBAL_KO_NOT_AUTHORITATIVE) return MARVEL_GLOBAL_KO_IGNORED;
    if(authority!=MARVEL_GLOBAL_KO_AUTHORITATIVE||!scene||!sender||sender->kind!=OBJ_ENEMY||!publish)
        return MARVEL_GLOBAL_KO_UNAVAILABLE;
    return publish(ctx,scene,sender)?MARVEL_GLOBAL_KO_DELIVERED:MARVEL_GLOBAL_KO_OWNER_ERROR;
}
