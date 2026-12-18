#ifndef MARVEL_ENEMY_BURNING_H
#define MARVEL_ENEMY_BURNING_H

#include <stdbool.h>

typedef struct {
	float x, y, z;
} MarvelBurnPosition;

typedef enum {
	MARVEL_BURN_UNBOUND,
	MARVEL_BURN_SKIPPED,
	MARVEL_BURN_APPLIED
} MarvelBurnOutcome;

/* All handles are actual live typed engine objects, used synchronously.
 * The provider owns the real status list, damage instance, result and FX.
 * A complete callback table alone is NOT proof that a provider exists. */
typedef struct {
	void *owner;
	bool (*is_live_typed_enemy)(void *owner);
	bool (*eligible_damaging_result)(void *owner, const void *result,
	    const void **live_damage, const void **original_damage_type);
	bool (*live_damage_is_fire)(const void *live_damage);
	bool (*is_weak_against_fire)(void *owner);
	bool (*has_burning)(void *owner);
	const char *(*original_burning_fx_path)(const void *original_damage_type);
	void (*set_burning_fx_path)(void *owner, const char *path);
	void (*add_burning_indefinite)(void *owner); /* real Add; invokes OnStarted */
	void *(*live_damage_owner)(const void *live_damage);
	bool (*is_projectile)(const void *actor);
	void *(*projectile_owner)(const void *projectile);
	void (*set_instigator)(void *owner, void *actor);
	void *(*clone_live_damage)(const void *live_damage);
	void (*set_residual)(void *owner, void *clone);
	bool (*result_is_knockdown)(const void *result);
	void (*on_burning_started)(void *owner, bool knockdown);
} MarvelBurnEntry;

typedef struct {
	void *owner;
	bool (*is_live_typed_enemy)(void *owner);
	void (*set_detonated)(void *owner, bool detonated);
	float (*authored_recovery_time)(void *owner);
	void (*set_recovery_timer)(void *owner, float seconds);
	void *(*burning_fx)(void *owner);
	void (*play_detonate)(void *fx); /* exact nonloop, speed 1 */
	void (*unlink_fx)(void *fx);
	MarvelBurnPosition (*position)(void *owner);
	void (*set_fx_position)(void *fx, MarvelBurnPosition position);
	const void *(*tinted_flash_animation)(void *owner); /* null if absent */
	const void *(*burning_flash_animation)(void *owner);
	void (*stop_tinted_flash)(void *owner);
	void *(*instigator)(void *owner);
	bool (*has_damage_authority)(void *actor);
	void *(*residual)(void *owner);
	void (*refresh_attack)(void *residual, bool source_arg);
	void *(*apply_direct)(void *owner, MarvelBurnPosition pos,
	    void *residual, int vuln_index);
	bool (*result_is_unaffected)(const void *result);
	/* True typed AttackResultEx cast/store, not a synthesized bool result. */
	void (*retain_current_hit)(void *owner, void *result);
	const void *(*resolved_detonation_attack)(void *owner);
	float (*authored_detonation_radius)(void *owner);
	/* Must preserve stock credited scene/camera/Enemy retained wave,
	 * backwards iteration, excluded victim, and no supplied damage.
	 * May receive a null reread instigator or unresolved cached AttackStats;
	 * no lookup or default is licensed by either. */
	void (*explode_on_enemies)(void *instigator, const void *attack,
	    MarvelBurnPosition pos, float radius, void *excluded_victim);
} MarvelBurnDetonation;

MarvelBurnOutcome marvel_enemy_burn_enter(const MarvelBurnEntry *ops,
    const void *result);
/* The actual automatic/landed source branch has already chosen detonation.
 * Do not add a common duplicate guard here or clear the auto timer. */
MarvelBurnOutcome marvel_enemy_burn_detonate(const MarvelBurnDetonation *ops);

#endif
