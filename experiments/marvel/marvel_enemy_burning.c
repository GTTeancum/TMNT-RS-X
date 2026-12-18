#include "marvel_enemy_burning.h"

#include <stddef.h>

MarvelBurnOutcome marvel_enemy_burn_enter(const MarvelBurnEntry *o,
    const void *result)
{
	if (!o || !o->owner || !o->is_live_typed_enemy ||
	    !o->eligible_damaging_result || !o->live_damage_is_fire ||
	    !o->is_weak_against_fire || !o->has_burning ||
	    !o->original_burning_fx_path || !o->set_burning_fx_path ||
	    !o->add_burning_indefinite || !o->live_damage_owner ||
	    !o->is_projectile || !o->projectile_owner || !o->set_instigator ||
	    !o->clone_live_damage || !o->set_residual ||
	    !o->result_is_knockdown || !o->on_burning_started ||
	    !o->is_live_typed_enemy(o->owner))
		return MARVEL_BURN_UNBOUND;

	const void *live = NULL;
	const void *original_type = NULL;
	if (!o->eligible_damaging_result(o->owner, result, &live, &original_type))
		return MARVEL_BURN_SKIPPED;
	if (!live || !original_type)
		return MARVEL_BURN_UNBOUND;
	if (!o->live_damage_is_fire(live) || !o->is_weak_against_fire(o->owner) ||
	    o->has_burning(o->owner))
		return MARVEL_BURN_SKIPPED;

	const char *path = o->original_burning_fx_path(original_type);
	if (path && path[0])
		o->set_burning_fx_path(o->owner, path);
	o->add_burning_indefinite(o->owner);

	void *owner = o->live_damage_owner(live);
	void *instigator = owner && o->is_projectile(owner)
	    ? o->projectile_owner(owner) : owner;
	o->set_instigator(o->owner, instigator);
	void *clone = o->clone_live_damage(live);
	o->set_residual(o->owner, clone);
	o->on_burning_started(o->owner, o->result_is_knockdown(result));
	return MARVEL_BURN_APPLIED;
}

MarvelBurnOutcome marvel_enemy_burn_detonate(const MarvelBurnDetonation *o)
{
	if (!o || !o->owner || !o->is_live_typed_enemy || !o->set_detonated ||
	    !o->authored_recovery_time || !o->set_recovery_timer ||
	    !o->burning_fx || !o->play_detonate || !o->unlink_fx ||
	    !o->position || !o->set_fx_position || !o->tinted_flash_animation ||
	    !o->burning_flash_animation || !o->stop_tinted_flash ||
	    !o->instigator || !o->has_damage_authority || !o->residual ||
	    !o->refresh_attack || !o->apply_direct || !o->result_is_unaffected ||
	    !o->retain_current_hit || !o->resolved_detonation_attack ||
	    !o->authored_detonation_radius || !o->explode_on_enemies ||
	    !o->is_live_typed_enemy(o->owner))
		return MARVEL_BURN_UNBOUND;

	void *victim = o->owner;
	o->set_detonated(victim, true);
	o->set_recovery_timer(victim, o->authored_recovery_time(victim));
	void *fx = o->burning_fx(victim);
	if (fx) {
		o->play_detonate(fx);
		fx = o->burning_fx(victim);
		if (!fx)
			return MARVEL_BURN_UNBOUND;
		o->unlink_fx(fx);
		fx = o->burning_fx(victim);
		if (!fx)
			return MARVEL_BURN_UNBOUND;
		MarvelBurnPosition pos = o->position(victim);
		pos.y += 0.003f;
		o->set_fx_position(fx, pos);
	}
	const void *flash = o->tinted_flash_animation(victim);
	if (flash == o->burning_flash_animation(victim))
		o->stop_tinted_flash(victim);

	void *instigator = o->instigator(victim);
	if (!instigator || !o->has_damage_authority(instigator))
		return MARVEL_BURN_APPLIED;
	void *residual = o->residual(victim);
	if (residual) {
		o->refresh_attack(residual, false);
		MarvelBurnPosition pos = o->position(victim);
		residual = o->residual(victim);
		void *received = o->apply_direct(victim, pos, residual, -1);
		if (received && !o->result_is_unaffected(received))
			o->retain_current_hit(victim, received);
	}
	/* Retail checks authored ID for a diagnostic at this point, but
	 * ParisEngine Assert.Throw ends in a no-op. It is not a branch. */
	instigator = o->instigator(victim); /* source rereads after virtual direct hit */
	const void *attack = o->resolved_detonation_attack(victim);
	MarvelBurnPosition pos = o->position(victim);
	float radius = o->authored_detonation_radius(victim);
	o->explode_on_enemies(instigator, attack, pos, radius, victim);
	return MARVEL_BURN_APPLIED;
}
