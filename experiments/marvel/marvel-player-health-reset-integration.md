# One optional shared health-reset call site, not a second Player reset

Source-only optional callback contract. Native main pinned f9c4882; default TMNT does not change. Not wired, built or tested.

At `source/character.c:charReset`, keep the existing body/Animator/equipment reset and attack resets. Replace its HP section **only under verified Marvel ordinary Player profile** with `marvel_reset_player_health`. If unselected, the exact old `c->hp = c->maxHP; hpChanged(c); c->minHP = 0;` remains. Common continuation still resets CanBeHurt, invulnerability, blink, freeze and other Character state. The opted-in caller must supply status propagation: native charReset's current void shape isn't permission to conceal failed lookup or then fall through to healing. Resolve the real lifecycle/provider before optional shared reset and abort/flag a failed actor operation instead of applying legacy heal on failure. This helper does not own that outer actor admission status path.

Resolve the object actually installed in the DamageTaker health-stat equivalent. `marvel_fixed_hero_bind` and its actual `attach_native_health_owner` provider at SetPlayerInfo can install a stable fixed binding. **Do not call bind again or infer the source from current actor registry/PlayerInfo during Reset**: actor clears its own PlayerInfo and hero caches before the inherited reset, but neither Reset nor minimum setter changes the installed HealthStat. A previously attached successful fixed-slot adapter must retain independent participant+fixed-index ownership until actual replacement or Player.Uninit. If the actor is genuinely new, use the real initial/default installed stat, not a null or fictitious fixed hero.

The callback maps to the actual virtual MINIMUM setter, not a raw HP saver. In PlayerHealthStat it stores max(0,new_min), rereads current HP from its own retained fixed HeroInfo, then calls normal set_HP with that same value. Authored prologue uses the effective floor 1 with live StageData; otherwise configured min; clamp upper is that same hero's actual MaxHP. Use actual shared setter/provider; don't reroute through the raw `marvel_hero_energy` direct HP debit, call unrelated unconditional hpChanged, save/restore HP via shadow data, write MaxHP or copy from the roster-current hero. For an actual default-type HealthStat, use that type's existing setter, not a fabricated fixed-slot substitute.

Current private `MarvelFixedHeroOps` exposes real owner attach and read, but no retained DamageTaker-handle lookup or virtual min setter. These two callbacks are an explicit missing native binding, not a claim that they already exist. This seam is intentionally not generalized to enemies or other native characters.

The StageData prologue flag is derived, not a serialized field: ParisEngine
StageList.Setup invokes each typed StageData.Setup, which compares
StageData.Name to the exact case-sensitive string `Prologue`. It does not
infer this from index zero, room path, name prefix or localized title.
Read that exact current stage owner when the HP setter runs, rather than
initializing the floor from a cached home room. The fallback to raw MinHP
is for a known absent StageData, not an unrecognized or stale provider.

The specialized fixed-slot setter's signed-int ParisMath.Clamp treats an
inverted range as collapsed at its lower edge. A normal TMNT HP write is
still the common case for ordinary TMNT, but that shared setter does not
provide this behavior or select the Marvel fixed slot. Isolated helpers
here express only the two verified product predicates; no new HP storage
or bypass of the genuine native owner.
