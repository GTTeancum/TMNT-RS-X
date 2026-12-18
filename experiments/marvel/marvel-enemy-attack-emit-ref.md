# Direct Enemy attack reference: narrow opt-in emitter join

The native Enemy already owns the actual attack execution and the shared
AttackList. It does not own the original ordered EnemyAttackSettings:

* Native enemy.c:629 requests its existing combat slot/token, then its
  post-admission dispatcher selects native default or class-specific state.
  enemyInit at :5149 resolves seven existing slot refs through attackAt;
  the special four refs at :5162–5165 are also fixed. Native finish at
  :3324 can follow an AttackStats NextStationaryAttack, then checks name
  against attack2/finisher to choose next state. None is the actor's
  owned EnemyAttackSettings identity + its actual byte CurrentAttackStep.
* Safe reuse is the already-retained global AttackList, access by integer
  ordinal, and Character Start/Update/Stop primitives once the actual
  product selector owns its settings/step. Reusing the exact global attack
  object across multiple settings and steps preserves identity; a copy
  or one ordinal indexed solely by source attack would lose occurrence and
  settings behavior. Do not re-create combat slots, timers, registry, or
  approximate an ordered step through NextStationaryAttack.

## Smallest insertion that could actually emit an association

1. Capture ordered properties from the *actual typed object occurrence*
   before name-keyed export or level filtering. The real bounded cooked
   scene visitor already supplies this; TMNT's legacy C# exporter loops
   real Scene.GameObject2dList at LevelExport.cs:389 but its stock Dump
   and attack catalog at :690 do not authorize a Marvel identity.
2. Finish the product's actual global attack append transaction around
   pack_attacks.py:28's equivalent authoritative append; retain existing
   forward/reverse attack witness for that same ordered catalog. Stock
   pack attacks takes name-keyed JSON so does not supply a product witness.
3. In the product level path, wait until the **same typed actor** has
   emitted the Enemy data row and associated LvlObject, then stage the
   direct ref next to the existing output witness. For legacy location
   comparison, pack_level.py:426 assigns Enemy data from len(enemies),
   :683 appends it, then :972 appends actual LvlObject.kind/data.
   An occurrence observed at only :426 or assigned before the mode filters
   could be omitted; deducing after serialization by order or actor names
   doesn't verify either append. Do not use the existing level_format.py
   :2111 attack name lookup because a missing string maps to -1 and ordinal
   zero is not an absent reference.

The optional in-process function takes the genuine retained occurrence,
observed actual Enemy+object append and the real completed global owner
through **existing** AttackLineageOps. It joins the final GUID via global
first match (ambiguous duplicate fails closed), checks original melee
assignability, looks up the unique actual attack append and requires matching
reverse observation. Returns only bounded object/enemy/attack ordinals plus
family/settings/step. It emits nothing on its own. The one callback must
authenticate occurrence against actual source actor visitation and both
emissions, not merely trust a numeric source slot. No new stand-in
provider is supplied. Repeated references to one global attack are valid;
one authenticated occurrence is still selected by the real retained actor.

Native publication remains conditional on actual supported cooked extension
loader owning the ordered occurrence data and whole-level acceptance; it
must match attached Enemy via LvlObject.data and re-verify the global
mounted AttackList as usual before returning attackAt from that owner. The
existing attack verifier handles actual TATK bytes/class at mount; this
prep step deliberately doesn't duplicate it. No concrete product emitter,
positive typed native actor selection or wire ABI exists here today; the
ordinary TMNT build, fixed seven slots, and level packing remain untouched.
