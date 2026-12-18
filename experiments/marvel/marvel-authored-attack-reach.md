# Authored attack reach at the original query

When an authored reach override is present, the original returns it
exactly, even the all-zero rectangle, before reading any animation or
projectile steps. Otherwise use the true selected animator's start,
loop and recovery phases in order. The exact Enemy grab animations can
use a named primary GrabBox; equipment still uses its unnamed boxes.
Absent clip, exact empty rectangle and unavailable provider are distinct.

Only the authored add-projectile flag folds reach from each ordered
effective step. Skip a genuine null backing reference. For every
bound step, use the actual projectile reach plus that step's range
adjustment. This is the original decision geometry, not a hitbox,
spawn request, or a second overlap pass.

Native packed geometry is not automatically equivalent. It filters out
nonpositive boxes, can normalize names, narrows coordinates and may
select a different duplicate clip. Existing typed export already sees
the complete clip/frame/box ordinals, signed coordinates and exact
name before this filtering. Borrow the native unnamed cache only
under proven per-clip equivalence. Use the existing rectangle
operations within representable bounds; the helper does not guess
overflow handling or fallback boxes.

The optional existing charGetAttackReach entry is not enabled:
actual primary/equipment phase geometry and effective ordered steps
remain unbound. No stock pack change, collision edit, build or test.
