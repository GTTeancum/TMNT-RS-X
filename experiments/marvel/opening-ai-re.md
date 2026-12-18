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
