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
