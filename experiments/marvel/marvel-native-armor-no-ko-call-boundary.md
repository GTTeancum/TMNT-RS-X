# Unapplied ArmorNoKO native call boundary

The one verified native splice is `source/character.c` static
`internalHurt`, between its existing early HP snapshot and virtual
`c->cvt->hurt(c,s,&dmg)` (1310–1326, pinned TMNT main). The **replaceable
piece** is the local-copy/raw-cap block at 1314–1324, not either call site,
the virtual Hurt implementation, or the attack-result publisher.

The only native callers in this checkout are boxed `charApplyAttack` (1426)
and direct `charApplyAttackDirect` (1463). Both construct a distinct incoming
result value with `r.damage = *d` (1382 and 1451) before the shared call.
`internalHurt` accepts the incoming hit read-only as `dIn`, uses its own
local stack value for `dmg`, and gives only that pointer to synchronous
virtual Hurt. The result is passed separately to the pending/dispatch owner
(1367, 1278–1286). Do not redirect this result to the local value or publish
the latter's address. This preserves the cap's ownership separation; it
does not recover the rest of retail's object-reference semantics.

## Exact opt-in splice, deliberately not installed

Leave the complete native default branch intact when the product is not
Marvel. For a positively bound Marvel base InternalHurt cap path, in that
function:

1. Retain the genuine pre-hit alive/result HP snapshot, independent of the
   cap. Evaluate the original hit `dIn` through the installed Marvel
   effective-damage provider at the actual call point. Build
   `MarvelNoKOCapView` from the live owner with the actor flag, actual
   current-attack absence or typed effect, concrete Player-type proof,
   actual Recovery state, and real virtual HP reader. Run
   `marvel_no_ko_cap_decide` for the verified base InternalHurt route.
2. Only for `MARVEL_NO_KO_CAP_APPLIED`, initialize the **existing**
   `DamageInfo dmg` from `*dIn` as a local shallow native value. Bind
   that value through the actual provider as this call's mutable hit
   view, with the source type/attack linkage still shared but per-hit fields
   read from the local value. Then read fresh virtual HP and call
   `marvel_native_damage_cap_write(&dmg, marvel_no_ko_cap_after_clone(...))`.
   Pass only the local copy to the existing virtual Hurt boundary, after
   required Marvel reinforcement snapshots. Existing callback must
   reevaluate effective damage from the very hit it receives; the cap's
   original effective number is not an input to virtual Hurt.
3. `NOT_APPLIED` is not a stock-cap/default fallback on a selected Marvel
   route: original takes a distinct forced-KO arm if requested, otherwise
   passes the original hit through. The forced arm and any original-instance
   mutation cannot be supplied by this cap splice. An unsupported/unavailable
   result likewise does not translate into raw default damage, ordinary Hurt,
   canonical Unaffected, or a new duplicate event. Do not treat “not applied”
   and “product not selected” as the same decision.

## Activation is not yet justified

A real, source-verified runtime binding must exist **upstream of the first
affected mutation**. Merely detecting that the provider cannot resolve an
identity at the cap splice is too late: boxed/direct currently modify hit
history and attacker attribution, and potentially register the hit, before
`internalHurt`. Both also have their own prior effective-damage decisions.
Do not add a silent early return in the void shared routine and let direct
report success. A selected, unbound product route must not advertise or enter
this handler; exact caller-side failure/admission and preexisting route
phases need an owning integration decision, not an invented result.

In current source there is no installed typed AttackStats/current-hit
identity, no actual per-hit effective type owner covering the local clone,
no proven conversion of native `c->cvt->hurt` to the Marvel virtual
damage/reinforced route, and no Marvel result/forced-KO handling at these
boundaries. The retained native `hurt` slot is the reuse point, not evidence
that its current implementers are compatible. A pointer-keyed provider cannot
assume the new stack address is a registered authored hit; likewise it cannot
borrow the original mutable damage fields to evaluate the clone. No new
synthetic hit identity, global lookup or content encoding proposed.

Source-only. No native edit, build, test, runtime generation or push.
