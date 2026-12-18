# Opening enemy selection: source trace, not a parity claim

The former diagnostic hard-wires the close ordinary Attack1. The native
port cannot use that as its chooser. The game checks the selected-attack
timer and current target, obtains a target range category, and recomputes
ordered melee/ranged entries. Candidate attack validity depends on authored
chance/reaction, target state and modifiers; successful selection updates the
attack-delay timer and combat-ring layer, while failure consumes a separately
authored delay draw. If no candidates are admitted, the chooser doesn't draw a
selection number at all.

The engine uses one shared Mersenne Twister stream for this path, not a
per-enemy roll. The weighted step samples an inclusive integer interval
then walks candidates in order with the recovered inclusive float boundary.
It draws even for one admitted candidate. Explicit attack IDs in the two
next-encounter run-ins take a different entry call and must not consume an
ordinary chooser roll to pick that attack.

The explicit-seed RNG and bounded weighted C source are uncompiled and
untested. Do not wire them into the port until the game-wide seed/call
ordering and complete selection filters/clocks for the opening are resolved.
Default construction mixes a master stream, host time and a GUID-derived
hash. A fixed diagnostic seed is not the original session seed.

## Ordinary chooser for the six opening enemies

The actual scene serializes three melee entries and zero ranged entries per
opening Bug. The ordered straight candidates are the ordinary Attack1
(weight 95) and Attack1 → Attack1 → Attack3 finisher (weight 5; own
three-second cooldown). The third candidate is JumpAttack (weight 100),
but it accepts only an upward target relative to the engine’s half
FlightFloorOffset cutoff. None of the three accepts downward targets.
Their common self-HP eligibility range is inclusive 0 to 1.

These are weights, not clean percentages: integer selection includes
both interval endpoints, and the bucket boundary belongs to the prior
positive candidate. Since ranged count is zero, the range-category
choice itself does not draw for these actors. No eligible candidate
means no weighted draw but a new 0.1–0.3 second retry-delay draw.
A selected candidate consumes a distinct 0.5–1.5 second delay draw.
At timer>0 or no target, the call does not draw or reset the old selection.

The uncompiled, unwired `bug_attack_choice` source covers only this
ordinary chooser call with the original reaction=0/no optional depth
check route. It does not declare any attack ready, grant a combat-ring
slot, resolve a reaction attack, advance caller clocks, or perform motion
or damage. Those are separate native source paths and remain under RE.

## Why chooser-only playback cannot reproduce the stream

Before the chooser, Enemy.Reset already draws the initial flight-switch
delay, including on a grounded enemy. If the actor isn't authored
StartFlying it also draws a recovery delay (StartFlying instead sets that
timer to zero). Normal Idle entry can draw for its grab preference when
the sum of preference weights is positive, optionally then a distance
timer if the preceding state is 5, and always a roaming timer before the
normal selection call. The float range wrapper consumes a draw even when
its endpoints match. After the chooser picks and sets its delay, combat
ring layer selection can consume a further integer draw.

That is before optional reactive/preventive block, AI transitions or
other objects touching the same stream. Trace instance resets and actual
callback ordering, including paths that are inactive or frozen, before
wiring the stream to canonical playback. The new wrapper only reproduces
the float-range operation and remains uncompiled during the hold.

## Combat ring layer selection is not a uniform pick among available bits

For these melee entries the game sets the starting ring mask from the
first attack’s actual reach, padded by 32 on each side of X. It uses a
strict lower and inclusive upper comparison for each authored ring
offset, and defaults to close if no offset qualifies. When selecting,
only a layer with *both* actual left and right slots blocked for the
actor is removed. A layer pick is not yet an actual slot reservation.

The original helper named `GetEnabledBitCount` returns bit length, not
population count. A sparse remaining mask can therefore roll an ordinal
with no corresponding set bit; the caller defaults to medium. An empty
remaining mask still consumes a draw (swapped inclusive bounds −1..0)
and also defaults to medium. The unwired, uncompiled bounded C source
preserves that behavior rather than correcting it. Physical slot claims,
blocked-state lifetime, and release ordering are distinct follow-up RE.

## Jump attack is not an extra generic hop

The third choice points to the actual JumpAttack FSM and its own attack
record: 10 base damage, near-horizontal knockdown, authored start/loop/
recovery clips, and a vertical displacement setting of 390. The state
clears Flying and invokes base attack on Enter. Tick advances the start
clip to the loop only on animator completion, and only a descending
real Z velocity advances an already-looping attack to the fall clip.
It then independently checks live phase, IsOnGround and nonpositive
actual vertical speed, optionally plays Land, and changes to EnemyState
Idle (7), not the unrelated spawn-sequence Land state. This may follow
the animation change in the same callback. It never substitutes a fixed
landing timer or phase duration. The C dispatch requires the original
base-attack and animator callbacks and remains unwired/uncompiled.

The shared BaseStateAttack calls target refresh, then faces the *live*
target when authored, starts the current attack with source flags, and
marks interrupted until its normal update reports completion. If the
FSM already changed, the old Tick does not run attack update. Exit marks
a stop as continuing while next attack/delay/hop is active, so the enemy
stop path cannot apply the ordinary cooldown and discard its combo step
or release the token as if the attack had ended. Source-only
`bug_base_attack` holds that callback order; actual motion/attack effects
still need their own faithful native callbacks.

The ordinary three-strike combo continues only with its real required
combat slot. The next authored step is examined after incrementing the
step in the original caller. A projected distance squared at most 36
to the slot permits the next step without the further depth/X branch.
Farther away requires the next strike's signed Y depth and X between the
target and slot, or the source's inflated X range with the authored
KeepCurrentSpeedIfFromCombo flag. Both actual follow-up attack records
set that flag. The lunge branch writes the shared acceleration setting
to 120, replaces X speed using facing and keeps Y/Z speed, retains
gravity, and zeros only X/Y max speed. The standalone C returns these
commands; it is not the attack execution or actor collision.

The terminal FinishAttack path is separate from BaseStateAttack exit.
It clears the attack step and any spawn-attack flag, drops the target if
movement cooldown is positive, rereads the active slot, releases the
token there only if actually held, then releases the physical slot.
The next state follows *live* target and ground/flying/pit state:
Enemy Idle (7) with no target or unsupported air, Roaming (5) if it
still has a target but no slot, Seeking (8) if a slot remains. The actual
FSM transition invokes its own Exit synchronously; the helper does not
fake a second exit or assume lack of a slot implies lack of cooldown.
This bounded source excludes grudge/boss continuation.

For the actual ordinary melee start, source order is per-entry cooldown
write and priority reset, set current step to zero and current entry,
resolve the actual first attack, clear selected-next choice and its
timer, then enter the corresponding original FSM (9 melee or 24 jump).
The same entry-scoped cooldown is distinct from the global enemy
attack cooldown. Its Tick subtracts from positive cooldown even when it
crosses zero; priority starts accumulating on a subsequent eligible entry.
These calls are now separate source-only helpers, not wired into the old
diagnostic and not compiled during the hold.

The point of launch is the Enemy.PlayAttackAnimation override for
JumpAttack **phase 2**, before the base loop clip starts. Phase 1 makes a
full ResetSpeed (including displacement overrides/factors), not a launch.
The authored jump's horizontal impulse speed/deceleration are 100/10,
vertical impulse speed 390; zero Y, caps and Z acceleration are written
from the live global gravity configuration in source order. Phase 3
changes the clip without rewriting that motion. These are the attack
impulses, not the separate AttackerVerticalMovement fields (disabled
in this authored attack).

For the two authored single-clip melee records (Attack1 and Attack3),
the source update finishes a missing current attack or a qualifying
finished animator clip; it does not use a fixed elapsed attack duration.
The implementation deliberately accepts only the authored no-loop,
no-recovery, no-live-homing path. Callback animation-name comparisons
come from the actual armature, including empty/absent flags, rather than a
guess about an attack's visually similar pose.

The normal reactive Block is a live Player.StartAttack event. After
the base start, message #38 reaches each real registered receiver; an
eligible current-target Bug in Roaming, Idle or Seeking draws from the
shared stream after resolving the real damage type, before its real
CanBlock and projected-distance checks. When accepted it faces the
sender, enters the configured Block state synchronously, then sends
its own #103 event with the sender. A permitted ordinary nonprojectile
message clears the previous-projectile flag; unrelated or ineligible
object states return earlier. This source path does not pin a synthetic
0.05 draw, and does not itself decide shield contact or damage.
