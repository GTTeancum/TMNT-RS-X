# Typed HealthPickup: existing claim and completion, dual-hero effect only

This is the global HealthPickup subtype, not a stage whitelist. The owned
cooked scene inventory establishes actual authored HealthPickup rows, and its
existing typed visitor consumes the actor→Pickup→HealthPickup chain.
HealthPickupReadWriter supplies HealAmount, HealAmountIfDead and PlayHealVO;
the Pickup parent supplies ApplyToInactivePlayer and ApplyToAll. Require
that provider and real body/installed-health bindings. No imported data,
numeric assets or encounter-specific behavior is staged.

- **Eligibility vs application.** CanPickup first refuses dead collector,
  then accepts their actual HP<MaxHP. It separately resolves SecondaryPlayer
  for HP and MaxHP and accepts HP<MaxHP without a secondary death/flag gate.
  Only after *both* below-cap checks fail, positive HealAmountIfDead and
  ApplyToInactivePlayer invite a read of the collector's bound
  SecondaryHeroInfo HP==0. This fixed alternate slot is not a new lookup
  of the seat's current active body. Do not reduce to 'can actually heal'
  or turn an unbound required secondary into denial. TestCanPickup remains
  the parent owner, including ApplyToAll's any actual actor traversal.
- **Capture and processing.** Original StateIdle runs after accepted
  collision, TestCanPickup and actual pickup authority. It captures the
  collector and separately its actual SecondaryPlayer (if absent calls
  GetSwappingPlayer) before original collected-state entry. Preserve
  this capture and the shared completion trigger/timing and once latch.
  Stock StateCollected only advances the existing local clock under real
  authority while below float .1; on the crossing it sends a targeted
  self-message with the original anonymous flag. Pickup.ProcessMessage first
  calls its common base, then that receiver restores the flag and invokes
  CompletePickup(true). This binding runs at the existing native
  completion owner, not at claim, timer arm, or both. Do not route a raw
  retail message number into TMNT.
  Anonymous/ApplyToAll traversal remains existing generic owner and passes
  each actor with null secondary where original does. Do not re-claim,
  put a new timer in the effect, force a render cue, or run the old Pizza
  effect on top of this branch.
- **Primary.** Application asks IsDead again. A dead primary proceeds only
  if authored revive amount positive and its live GetSwappingPlayer isn't
  dead. A qualifying primary still needs actual local owner and HP<MaxHP.
  Re-read primary IsDead to choose exact signed authored amount, then use
  Character.Heal(int) on the addressed actor's installed DamageTaker.
  This setter can return no positive heal; stock ignores that return and
  still calls Character.PlayHealFX and (if the pre-heal read was dead) the
  actual primary revive sound. Preserve PlayHealFX's own visibility/Active
  gates. Do not call Player's overloaded revive/teleport, invent a
  full-heal fallback for negative amounts, or re-check CanPickup here.
- **Captured secondary.** Only actual ApplyToInactive plus nonnull captured
  secondary opts into this step. If it is currently dead, require positive
  revive amount and a fresh nondead read of the already-processed primary.
  In either case require secondary HP<MaxHP then re-read its death status
  to choose heal vs revive and invoke the same Character.Heal owner. No
  raw Active/isLocal gate and no additional heal FX in this branch. Its
  revive sound is the **collector's** current character's authored
  ReviveInactiveSound; not the secondary's own ordinary revive sound.
- **Sounds.** Collected enter's base pickup sound/typed pickup VO remain its
  preexisting owners. HealthPickup.PlayPickupSounds additionally plays the
  collector's authored HealSound when PlayHealVO at completion, after
  effect, with real target only, even if no hit points were changed. The
  pickup's original once/despawn flow stays at the shared completion,
  independent of a positive-heal return.

Native main `source/pickup.c` (544a9df) has the precise decision family:
`canPickup` (~63), `applyPickupEffect` (~107), and one
`completePickup` (~172). Future opted-in typed HealthPickup uses its own
callbacks at these phase points; dispatch the optional subtype PlayPickupSounds
after effect and before the existing hasApplied store, not a second
consume. Native Pizza helper `healEffect/healPlayer` adds native FX
before a raw body-HP write and treats nonpositive amount as full heal.
It is not the product heal setter; reuse underlying actual retained
health/FX/audio services only. Legacy pickup/state behavior stays unchanged.
The callbacks require the genuine fixed hero actor/health provider; they
do not create a body, retain a new resource, or resolve raw scene data.
No native changes, execution, building, testing, exports, or push.
